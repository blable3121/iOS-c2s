/*
 * AirDrop's radio on the BCM4375: between awdl0 (board/awdl0.c, which speaks Apple's link) and our part of the chip's program
 * (tools/bcm4375/listen.c), which hears a channel and sends frames as they are. awdl0 asks for the radio and gives it frames
 * from under its own lock, so both are only put down here; a thread of its own does the talking to the chip.
 *
 * On the air we are the station: its address is the one the chip acknowledges frames to, and awdl0 translates its own to it.
 */
#include <kern/clock.h>
#include <kern/kalloc.h>
#include <kern/locks.h>
#include <kern/sched_prim.h>
#include <kern/thread.h>
#include <pexpert/pexpert.h>
#include <sys/errno.h>
#include <sys/param.h>
#include <sys/systm.h>

#include "bcm4375.h"
#include "awdl_link.h"
#include "awdl_air.h"
#include "log.h"

#define WAITING         48
#define FRAME_MOST      1600
#define RATE_6M         12u             /* in half Mbit/s, as the chip's program has them */
#define RATE_24M        48u

struct outgoing { uint64_t until; int token; uint16_t length; uint8_t frame[FRAME_MOST]; };

static LCK_GRP_DECLARE(radio_group, "hakios_bcm_awdl");
static LCK_MTX_DECLARE(radio_lock, &radio_group);
static struct outgoing *waiting;
static unsigned first, count;
static bool wanted, changed;
static volatile bool on;
static int wake;                        /* (its address is what the thread sleeps on) */
static uint8_t station[6];
static uint32_t all_count, heard_count, sent_count, refused_count, late_count;

static uint64_t
now_us(void)
{
	uint64_t ns = 0;

	absolutetime_to_nanoseconds(mach_absolute_time(), &ns);
	return ns / 1000;
}

int
radio_awdl_enable(int ask, __unused const uint8_t mac[6])
{
	if (waiting == NULL) {
		return ENODEV;
	}
	lck_mtx_lock(&radio_lock);
	wanted = ask != 0;
	changed = true;
	if (ask == 0) {
		count = 0;
	}
	lck_mtx_unlock(&radio_lock);
	thread_wakeup((event_t)&wake);
	return 0;
}

int
radio_awdl_tx(const uint8_t *frame, size_t length, int token, uint64_t for_us)
{
	int error = EAGAIN;

	if (waiting == NULL || length > FRAME_MOST) {
		return EINVAL;
	}
	lck_mtx_lock(&radio_lock);
	if (on && count < WAITING) {
		struct outgoing *o = &waiting[(first + count) % WAITING];

		memcpy(o->frame, frame, length);
		o->length = (uint16_t)length;
		o->token = token;
		o->until = now_us() + for_us;
		count++;
		error = 0;
	}
	lck_mtx_unlock(&radio_lock);
	thread_wakeup((event_t)&wake);
	return error;
}

/* On the chip's thread: a frame of the air. AWDL's have its BSS as their third address. */
void
bcm_awdl_heard(const struct bcm_heard *h, const uint8_t *frame, size_t length)
{
	all_count++;
	if (!on || length < 24 || memcmp(frame + 16, awdl_air_bssid, 6) != 0 || memcmp(frame + 10, station, 6) == 0) {
		return;
	}
	heard_count++;
	board_awdl_rx(frame, awdl_air_length(frame, length), (uint64_t)h->high << 32 | h->low, 1, h->strength, h->strength != 0);
}

static int
send(struct outgoing *o, uint32_t radio)
{
	static uint8_t ask[16 + FRAME_MOST];
	uint32_t head[4] = { radio, o->token >= 0 ? RATE_24M : RATE_6M, 0, o->length };

	memcpy(ask, head, sizeof(head));
	memcpy(ask + sizeof(head), o->frame, o->length);
	return bcm4375_command(ASK_SEND, ask, sizeof(head) + o->length);
}

static int
hear(uint32_t how, uint32_t radio)
{
	uint32_t ask[2] = { how, radio };

	return bcm4375_command(ASK_HEAR, ask, sizeof(ask));
}

/*
 * The other radio on AirDrop's channel: at the beginning, and again when a search for networks has taken it elsewhere. Its
 * address too: the frames' sender, that the chip acknowledges what comes for it.
 */
static int
to_channel(bool first_time)
{
	uint32_t spec = 0, to = AWDL_CHANSPEC;
	int error = bcm4375_other(false, "chanspec", &spec, sizeof(spec));

	if (error != 0 || spec == to) {
		return error;
	}
	error = bcm4375_other(true, "chanspec", &to, sizeof(to));
	if (first_time || error != 0) {
		hakios_say("bcm_awdl: the other radio from %#x to %#x: %d\n", spec, to, error);
	}
	return error;
}

static void
radio_runs(__unused void *parameter, __unused wait_result_t result)
{
	static struct outgoing now;
	uint32_t radio = 0, spec, says = 0;
	uint64_t looked = 0, said = 0;
	int error;

	for (;;) {
		bool have = false, ask;

		lck_mtx_lock(&radio_lock);
		ask = wanted;
		if (on && ask && count != 0) {
			now = waiting[first];
			first = (first + 1) % WAITING;
			count--;
			have = true;
		} else if (!changed) {
			assert_wait_timeout((event_t)&wake, THREAD_UNINT, 1000, NSEC_PER_MSEC);
			lck_mtx_unlock(&radio_lock);
			thread_block(THREAD_CONTINUE_NULL);
			lck_mtx_lock(&radio_lock);
			ask = wanted;
		}
		changed = false;
		lck_mtx_unlock(&radio_lock);
		if (ask && !on) {
			spec = 0;
			if ((error = bcm4375_get("cur_etheraddr", station, sizeof(station))) == 0) {
				error = bcm4375_get("chanspec", &spec, sizeof(spec));
			}
			/* (the station on channel 44 itself hears it; else the chip's other radio) */
			radio = (spec & 0xff) == 44 ? 0 : 1;
			error = error != 0 ? error : hear(2, radio);
			if (error == 0 && radio == 1) {
				uint8_t its[6] = { 0 };

				error = to_channel(true);
				if (bcm4375_other(false, "cur_etheraddr", its, sizeof(its)) == 0 && (its[0] | its[1] | its[2]) != 0 &&
				    memcmp(its, station, 6) != 0) {
					hakios_say("bcm_awdl: the other radio has an address of its own\n");
					memcpy(station, its, 6);
				}
				if (error != 0) {
					(void)hear(0, radio);
				}
			}
			says = 0;
			looked = said = now_us();
			hakios_say("bcm_awdl: listening with radio %u (the station is on %#x): %d\n", radio, spec, error);
			lck_mtx_lock(&radio_lock);
			on = error == 0;
			wanted = on && wanted;
			first = count = 0;
			lck_mtx_unlock(&radio_lock);
			board_awdl_state(error == 0, error, error == 0 ? station : NULL, 0);
		} else if (!ask && on) {
			on = false;
			error = hear(0, radio);
			hakios_say("bcm_awdl: off (%d); heard %u, sent %u, refused %u, too late %u\n", error, heard_count, sent_count,
			    refused_count, late_count);
			board_awdl_state(0, 0, NULL, 0);
		}
		if (on && radio == 1 && now_us() - looked > 1000000) {
			looked = now_us();
			(void)to_channel(false);
		}
		if (on && says < 6 && now_us() - said > 10000000) {
			said = now_us();
			says++;
			hakios_say("bcm_awdl: %u frames heard, %u of them AirDrop's; %u sent, %u refused, %u too late\n", all_count, heard_count,
			    sent_count, refused_count, late_count);
		}
		if (have) {
			unsigned outcome = BOARD_AWDL_TX_EXPIRED;

			if (now.token >= 0 && now_us() > now.until) {
				late_count++;
			} else if (send(&now, radio) == 0) {
				outcome = BOARD_AWDL_TX_ACKED;  /* (the chip repeats what is not acknowledged, and says nothing) */
				sent_count++;
			} else {
				outcome = BOARD_AWDL_TX_FAILED;
				refused_count++;
			}
			if (now.token >= 0) {
				board_awdl_tx_done((uint16_t)now.token, outcome);
				if (count == 0) {
					board_awdl_tx_flush();
				}
			}
		}
	}
}

/* Once the chip talks, and its program can listen. */
void
bcm_awdl_start(void)
{
	thread_t thread;

	if (waiting != NULL) {
		return;
	}
	waiting = kalloc_data(sizeof(*waiting) * WAITING, Z_WAITOK | Z_ZERO);
	if (waiting != NULL && kernel_thread_start(radio_runs, NULL, &thread) == KERN_SUCCESS) {
		thread_set_thread_name(thread, "wifi-awdl");
		thread_deallocate(thread);
	}
}
