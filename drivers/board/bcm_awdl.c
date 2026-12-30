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
#define NEIGHBOUR_STAYS_US 60000000u    /* its channel is kept for so long: a phone that shares falls silent for seconds */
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
/*
 * awdl_own=N: the other radio's address. 0, the usual: left as it is, the station's as well, and awdl0's is translated. 1: given
 * awdl0's: the chip has one for both, so the station's goes with it, is put back, and the network is lost for a moment (kernel 178
 * to 181 tried it). 2: the radio is taken down for it and up again. 3: awdl0 has the address iOS made for it, on the air too, and the
 * chip is not told: it hears what comes for it as it hears everybody's frames, and acknowledges nothing. Can be written while the phone
 * runs.
 */
volatile uint32_t bcm_awdl_own = 0;
extern volatile uint32_t awdl_wide;     /* what is announced of the radio (awdl.h) */
/*
 * awdl_amsdu=1: the other radio takes frames packed into one apart itself, as it does for a station. The chip gives us the first of the
 * pieces only (the later ones come without a header of their own), so it is told not to, and awdl_wire.c takes them apart.
 */
static uint32_t awdl_amsdu;
static uint8_t asked_for[6];            /* awdl0's address when the radio was asked for */
/*
 * awdl_channel=N: the channel, one of AWDL's three: 6, 44 or 149. 0, the usual: where the devices near are -- 149 first
 * (America, most of Asia), and while nobody is heard 44 (Europe) in turn, three seconds each. 1: each of the three for ten
 * seconds, whatever is heard. Can be written while the phone runs.
 */
volatile uint32_t bcm_awdl_channel;
static volatile uint64_t neighbour_at;  /* when a device of AWDL's was last heard, in us */
static uint8_t neighbour[6];
static uint32_t chip;                   /* which start of the chip's this is (bcm4375_starts) */
static uint32_t awdl_say;               /* awdl_say=1: the first frames of a neighbour and of ours written down */
static uint32_t channel_now;
static volatile uint32_t follow;        /* the channel the neighbours listen on, where it is not this one */
static uint32_t kinds[4], nan_count, apple_count;
static uint32_t all_count, heard_count, sent_count, refused_count, late_count;

static uint64_t
now_us(void)
{
	uint64_t ns = 0;

	absolutetime_to_nanoseconds(mach_absolute_time(), &ns);
	return ns / 1000;
}

void
radio_awdl_address(const uint8_t mac[6])
{
	if (waiting == NULL) {
		return;
	}
	lck_mtx_lock(&radio_lock);
	memcpy(asked_for, mac, sizeof(asked_for));
	if (bcm_awdl_own == 3) {
		memcpy(station, mac, sizeof(station));
	}
	lck_mtx_unlock(&radio_lock);
}

int
radio_awdl_enable(int ask, const uint8_t mac[6])
{
	if (waiting == NULL) {
		return ENODEV;
	}
	lck_mtx_lock(&radio_lock);
	wanted = ask != 0;
	changed = true;
	if (ask != 0) {
		memcpy(asked_for, mac, sizeof(asked_for));
	}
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

static uint32_t to_us[64], to_us_again; /* by kind, awdl_say=1; and how many of them were sent more than once */
static uint32_t data_alone;             /* data frames of anybody's to one receiver: what the radio can take in at all */

/* A frame in hexadecimal, 48 bytes a line. */
static void
say_frame(const char *whose, const uint8_t *frame, size_t length)
{
	static const char digits[] = "0123456789abcdef";
	char line[2 * 48 + 1];

	for (size_t at = 0; at < length && at < 480; at += 48) {
		size_t n = length - at < 48 ? length - at : 48;

		for (size_t i = 0; i < n; i++) {
			line[2 * i] = digits[frame[at + i] >> 4];
			line[2 * i + 1] = digits[frame[at + i] & 15];
		}
		line[2 * n] = 0;
		hakios_say("bcm_awdl: %s %3lu of %lu: %s\n", whose, (unsigned long)at, (unsigned long)length, line);
	}
}

/*
 * A neighbour that asks whether it may send in blocks (802.11 9.6.4.2) and is not answered asks on, hundreds of times, and sends
 * little else. The chip answers only for networks it has joined: at the second time of asking it is told no, and sends one by one.
 */
static void
blocks_declined(const uint8_t *frame, size_t length)
{
	static uint8_t who[6];
	static unsigned asked;
	static uint16_t number;
	uint8_t no[33] = { 0xd0 };

	if (length < 33 || frame[0] != 0xd0 || (frame[1] & 8) != 0 || frame[24] != 3 || frame[25] != 0) {
		return;
	}
	if (memcmp(who, frame + 10, 6) != 0) {
		memcpy(who, frame + 10, 6);
		asked = 0;
	}
	if (++asked < 2) {
		return;
	}
	memcpy(no + 4, frame + 10, 6);
	memcpy(no + 10, station, 6);
	memcpy(no + 16, awdl_air_bssid, 6);
	number++;
	no[22] = (uint8_t)(number << 4);
	no[23] = (uint8_t)(number >> 4);
	no[24] = 3;
	no[25] = 1;
	no[26] = frame[26];
	no[27] = 37;                            /* (declined) */
	memcpy(no + 29, frame + 27, 4);
	(void)radio_awdl_tx(no, sizeof(no), -1, 100000);
	if (asked < 5) {
		hakios_say("bcm_awdl: a neighbour is told to send one by one\n");
	}
}

/* On the chip's thread: a frame of the air. AWDL's have its BSS as their third address. */
void
bcm_awdl_heard(const struct bcm_heard *h, const uint8_t *frame, size_t length)
{
	all_count++;
	kinds[length != 0 ? frame[0] >> 2 & 3 : 3]++;
	if (length >= 28) {
		/* (who else is about: Wi-Fi Aware's groups, and whatever has Apple's number in it) */
		nan_count += frame[16] == 0x50 && frame[17] == 0x6f && frame[18] == 0x9a;
		apple_count += frame[0] == 0xd0 && frame[24] == 0x7f && frame[25] == 0x00 && frame[26] == 0x17 && frame[27] == 0xf2;
	}
	if (on && length >= 33 && frame[0] == 0xd0 && memcmp(frame + 4, station, 6) == 0 && memcmp(frame + 16, awdl_air_bssid, 6) == 0) {
		blocks_declined(frame, length);
	}
	if (awdl_say != 0 && length >= 10 && memcmp(frame + 4, station, 6) == 0) {
		static unsigned said;

		/* (a neighbour that opens a connection speaks to us alone, and stops when it is not acknowledged) */
		to_us[frame[0] >> 2]++;
		to_us_again += (frame[1] & 8) != 0;
		/* (networks answer a search, and what is acknowledged is counted: not of interest) */
		if (frame[0] != 0x50 && frame[0] != 0xd4 && (frame[1] & 8) == 0 && said++ < 200) {
			say_frame("to us", frame, length < 144 ? length : 144);
		}
	} else if (awdl_say != 0 && (station[0] | station[1] | station[2]) != 0) {
		static unsigned said;

		/* (the chip may turn a frame to its own address into another form: the address anywhere at the beginning, but as sender) */
		for (size_t at = 0; at + 6 <= length && at < 64 && said < 40; at++) {
			if (at != 10 && memcmp(frame + at, station, 6) == 0) {
				said++;
				hakios_say("bcm_awdl: our address at %lu: status %#x, begins at %u, chanspec %#x\n", (unsigned long)at, h->status,
				    h->begins, h->chanspec);
				say_frame("odd", frame, length < 144 ? length : 144);
				break;
			}
		}
	}
	data_alone += length >= 10 && (frame[0] & 0x0c) == 0x08 && (frame[4] & 1) == 0;
	if (awdl_say != 0 && length >= 16 && frame[0] != 0xd0 && (frame[4] & 1) != 0 && memcmp(frame + 10, neighbour, 6) == 0 && (neighbour[0] | neighbour[1] |
	    neighbour[2]) != 0) {
		static unsigned said;

		/* (who listens to which group, 33:33:00:00:00:16, is said over and over) */
		if (!(frame[4] == 0x33 && frame[9] == 0x16) && said++ < 200) {
			say_frame("the neighbour's", frame, length < 288 ? length : 288);
		}
	}
	if (!on || length < 24 || memcmp(frame + 16, awdl_air_bssid, 6) != 0 || memcmp(frame + 10, station, 6) == 0) {
		return;
	}
	heard_count++;
	neighbour_at = now_us();
	if (frame[0] == 0xd0 && memcmp(neighbour, frame + 10, 6) != 0) {
		static unsigned said;

		memcpy(neighbour, frame + 10, 6);
		/* (its country is ours: the "data path state", 12, has it after two bytes) */
		for (size_t at = 40; at + 7 <= length; at += 3u + (frame[at + 1] | (size_t)frame[at + 2] << 8)) {
			if (frame[at] == 12 && (frame[at + 3] & 4) != 0 && frame[at + 5] >= 'A' && frame[at + 5] <= 'Z') {
				board_awdl_country((const char *)frame + at + 5);
			}
		}
		if (awdl_say != 0 && said++ < 8) {
			say_frame("a neighbour", frame, length);
		}
	}
	board_awdl_rx(frame, awdl_air_length(frame, length), (uint64_t)h->high << 32 | h->low, 1, h->strength, h->strength != 0);
}

static int
send(struct outgoing *o, uint32_t radio)
{
	static uint8_t ask[16 + FRAME_MOST];
	uint32_t head[4] = { radio, o->token >= 0 ? RATE_24M : RATE_6M, 0, o->length };

	if (chip != bcm4375_starts()) {         /* (a radio that was not set up again: the chip dies of it) */
		return EIO;
	}
	memcpy(ask, head, sizeof(head));
	memcpy(ask + sizeof(head), o->frame, o->length);
	if (awdl_say != 0 && neighbour_at != 0) {
		static unsigned said, said_data;

		if (o->length > 4 && (o->frame[0] & 0x0c) == 0x08 ? said_data++ < 150 : said++ < 6) {
			say_frame("ours", o->frame, o->length < 288 ? o->length : 288);
		}
	}
	return bcm4375_command(ASK_SEND, ask, sizeof(head) + o->length);
}

static int
hear(uint32_t how, uint32_t radio)
{
	uint32_t ask[2] = { how, radio };

	return bcm4375_command(ASK_HEAR, ask, sizeof(ask));
}

void
radio_awdl_follow(unsigned channel)
{
	follow = channel;
}

/*
 * The other radio on AirDrop's channel: at the beginning, and again when a search for networks has taken it elsewhere. Its
 * address too: the frames' sender, that the chip acknowledges what comes for it.
 */
static int
to_channel(bool first_time)
{
	static const uint32_t in_turn[] = { 44, 149, 6 };
	static uint64_t turned_at;
	static bool narrow;                     /* (80 MHz were refused) */
	uint32_t spec = 0, to, channel = bcm_awdl_channel;
	int error;

	if (channel == 1) {
		channel = in_turn[now_us() / 10000000 % 3];
	}
	if (channel == 0) {
		channel = channel_now == 0 ? 149 : channel_now;
		if ((neighbour_at == 0 || now_us() - neighbour_at > NEIGHBOUR_STAYS_US) && now_us() - turned_at > 3000000) {
			channel = channel == 149 ? 44 : 149;
		} else if (follow != 0 && follow != channel && now_us() - turned_at > 1000000) {
			hakios_say("bcm_awdl: from channel %u to %u, where the neighbour listens\n", channel, follow);
			channel = follow;
		}
	}
	if (channel != 6 && channel != 44) {
		channel = 149;
	}
	if (channel != channel_now) {
		channel_now = channel;
		follow = 0;
		turned_at = now_us();
		board_awdl_channel(channel);
	}
	/* 80 MHz where there are: a neighbour's data comes that wide, only its action frames are 20 (44: the third of 36 to 48) */
	to = channel == 6 ? 0x1006 : narrow ? AWDL_CHANSPEC - 44 + channel : channel == 44 ? 0xe22a : 0xe09b;
	if (bcm_awdl_channel > 0x1000) {
		to = bcm_awdl_channel;
	}
	error = bcm4375_other(false, "chanspec", &spec, sizeof(spec));

	if (error != 0 || spec == to) {
		return error;
	}
	error = bcm4375_other(true, "chanspec", &to, sizeof(to));
	if (error == EIO && !narrow && channel != 6) {
		narrow = true;
		to = AWDL_CHANSPEC - 44 + channel;
		error = bcm4375_other(true, "chanspec", &to, sizeof(to));
	}
	if (first_time || error != 0) {
		hakios_say("bcm_awdl: the other radio from %#x to %#x: %d\n", spec, to, error);
	}
	return error;
}

/* The other radio's address made awdl0's (awdl_own=N). What it has in the end is the station's here, whatever was refused. */
static void
own_address(void)
{
	const uint32_t how = bcm_awdl_own, up = 2, down = 3;
	uint8_t mac[6], has[6] = { 0 }, before[6] = { 0 }, after[6] = { 0 };
	int error = 0, lowered = 0, raised = 0, back = 0;

	lck_mtx_lock(&radio_lock);
	memcpy(mac, asked_for, sizeof(mac));
	lck_mtx_unlock(&radio_lock);
	if (how == 3 && (mac[0] & 1) == 0 && (mac[0] | mac[1] | mac[2] | mac[3] | mac[4] | mac[5]) != 0) {
		memcpy(station, mac, sizeof(station));
		hakios_say("bcm_awdl: awdl0's own address on the air, not the chip's (awdl_own=3)\n");
		return;
	}
	if (how == 0) {                         /* (back from 3, while it runs) */
		if (bcm4375_other(false, "cur_etheraddr", has, sizeof(has)) == 0 && (has[0] | has[1] | has[2]) != 0) {
			memcpy(station, has, sizeof(station));
		}
		return;
	}
	if ((mac[0] & 1) != 0 || (mac[0] | mac[1] | mac[2] | mac[3] | mac[4] | mac[5]) == 0) {
		return;
	}
	if (how == 2) {
		lowered = bcm4375_command(ASK_OTHER, &down, sizeof(down));
	}
	if (bcm4375_get("cur_etheraddr", before, sizeof(before)) != 0) {
		return;
	}
	error = bcm4375_other(true, "cur_etheraddr", mac, sizeof(mac));
	/*
	 * The station's went with it (kernel 178, 179: it was thrown off its network and never let in again): put back. If the other
	 * radio's goes back with that one, there is one for both, and awdl0's is translated as before.
	 */
	if (bcm4375_get("cur_etheraddr", after, sizeof(after)) == 0 && memcmp(after, before, 6) != 0) {
		back = bcm4375_set("cur_etheraddr", before, sizeof(before)) != 0 ? -1 : 1;
	}
	if (how == 2) {
		raised = bcm4375_command(ASK_OTHER, &up, sizeof(up));
		(void)hear(2, 1);
		(void)to_channel(false);
	}
	if (bcm4375_other(false, "cur_etheraddr", has, sizeof(has)) == 0 && (has[0] | has[1] | has[2]) != 0) {
		memcpy(station, has, sizeof(station));
	}
	hakios_say("bcm_awdl: the other radio given awdl0's address (awdl_own=%u): %d (down %d, up %d); it has %s; the station's %s\n", how, error, lowered,
	    raised, memcmp(has, mac, 6) == 0 ? "it" : "another", back == 0 ? "stayed" : back > 0 ? "went with it, and was put back" :
	    "went with it, and COULD NOT BE PUT BACK");
	if (back != 0 && memcmp(has, mac, 6) != 0) {
		bcm_awdl_own = 0;               /* (one address for both: not tried again) */
	}
}

/* What the chip counted of what it was given to send: whether it leaves the antenna. */
static void
say_counters(void)
{
	static uint32_t all[1024];
	const uint16_t *head = (const uint16_t *)all;
	unsigned at = 4, end;

	bzero(all, sizeof(all));
	if (bcm4375_other(false, "counters", all, sizeof(all)) != 0) {
		return;
	}
	end = 4u + head[1] < sizeof(all) ? 4u + head[1] : sizeof(all);
	while (at + 4 <= end) {                 /* (kind, length, words) */
		const uint16_t *kind = (const uint16_t *)((const uint8_t *)all + at);
		const uint32_t *w = (const uint32_t *)((const uint8_t *)all + at + 4);

		if (kind[1] >= 64 && at + 4 + 64 <= end) {
			hakios_say("bcm_awdl: counters %#x: %u %u %u %u %u %u %u %u, %u %u %u %u %u %u %u %u\n", kind[0], w[0], w[1], w[2], w[3],
			    w[4], w[5], w[6], w[7], w[8], w[9], w[10], w[11], w[12], w[13], w[14], w[15]);
		}
		at += 4u + ((kind[1] + 3u) & ~3u);
		if (kind[1] == 0) {
			break;
		}
	}
}

static void
radio_runs(__unused void *parameter, __unused wait_result_t result)
{
	static struct outgoing now;
	uint32_t radio = 0, spec, says = 0, own_done = 0;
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
		if (on && chip != bcm4375_starts()) {
			/* it fell silent and was started again: from the beginning, once it has its network back or half a minute is over */
			on = false;
			hakios_say("bcm_awdl: the chip was started again: AWDL waits for it\n");
			board_awdl_state(0, 0, NULL, 0);
			for (unsigned i = 0; i < 30; i++) {
				uint8_t point[8] = { 0 };

				assert_wait_timeout((event_t)&chip, THREAD_UNINT, 1000, NSEC_PER_MSEC);
				thread_block(THREAD_CONTINUE_NULL);
				if (i >= 4 && bcm4375_command(WLC_GET_BSSID, point, sizeof(point)) == 0 && (point[0] | point[1] | point[2]) != 0) {
					break;
				}
			}
			channel_now = 0;
			neighbour_at = 0;
			lck_mtx_lock(&radio_lock);
			changed = true;
			lck_mtx_unlock(&radio_lock);
			continue;
		}
		if (ask && !on) {
			chip = bcm4375_starts();
			spec = 0;
			if ((error = bcm4375_get("cur_etheraddr", station, sizeof(station))) == 0) {
				error = bcm4375_get("chanspec", &spec, sizeof(spec));
			}
			/* (the station on channel 44 itself hears it; else the chip's other radio) */
			radio = (spec & 0xff) == 44 ? 0 : 1;
			error = error != 0 ? error : hear(2, radio);
			if (error == 0 && radio == 1) {
				uint8_t its[6] = { 0 };

				if (awdl_amsdu == 0) {
					uint32_t was = 0, none = 0, is = 0;
					int asked = bcm4375_other(false, "amsdu", &was, sizeof(was)), put = bcm4375_other(true, "amsdu", &none,
					    sizeof(none)), read = bcm4375_other(false, "amsdu", &is, sizeof(is));

					hakios_say("bcm_awdl: packed frames given whole: was %u (%d), put to 0 (%d), is %u (%d)\n", was, asked, put, is, read);
				}
				error = to_channel(true);
				if (bcm4375_other(false, "cur_etheraddr", its, sizeof(its)) == 0 && (its[0] | its[1] | its[2]) != 0 &&
				    memcmp(its, station, 6) != 0) {
					hakios_say("bcm_awdl: the other radio has an address of its own\n");
					memcpy(station, its, 6);
				}
				if (error != 0) {
					(void)hear(0, radio);
				} else {
					own_done = bcm_awdl_own;
					own_address();
				}
			}
			if (error == 0) {
				char country[12] = { 0 };

				/* (149 is not a channel of Europe's: there it stays the US) */
				if (bcm4375_get("country", country, sizeof(country)) == 0 && channel_now != 149 && country[0] >= 'A' && country[0] < 'X' &&
				    country[1] >= 'A' && country[1] <= 'Z') {
					board_awdl_country(country);
				}
				hakios_say("bcm_awdl: the radio's country is %.2s\n", country);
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
			if (own_done != bcm_awdl_own) {
				own_done = bcm_awdl_own;
				own_address();
				board_awdl_state(1, 0, station, 0);
			}
		}
		if (on && (says < 6 || bcm_awdl_channel == 1 || (awdl_say != 0 && now_us() - neighbour_at < 10000000)) && now_us() - said > 10000000) {
			said = now_us();
			says++;
			hakios_say("bcm_awdl: channel %u: heard %u (%u, %u, %u), %u of them AirDrop's, %u Wi-Fi Aware's, %u Apple's; %u sent, "
			    "%u refused, %u too late\n", channel_now, all_count, kinds[0], kinds[1], kinds[2], heard_count, nan_count,
			    apple_count, sent_count, refused_count, late_count);
			if (awdl_say != 0) {
				hakios_say("bcm_awdl: to us alone: %u data, %u with nothing in it, %u plain data, %u asks to send, %u asks what came, "
				    "%u acknowledgements, %u of lists, %u to do something; %u were repeats; %u data frames to anybody alone\n", to_us[0x88 >> 2], to_us[0xc8 >> 2],
				    to_us[0x08 >> 2], to_us[0xb4 >> 2], to_us[0x84 >> 2], to_us[0xd4 >> 2], to_us[0x94 >> 2], to_us[0xd0 >> 2],
				    to_us_again, data_alone);
			}
			say_counters();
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
	(void)PE_parse_boot_argn("awdl_channel", (void *)(uintptr_t)&bcm_awdl_channel, sizeof(bcm_awdl_channel));
	(void)PE_parse_boot_argn("awdl_say", &awdl_say, sizeof(awdl_say));
	(void)PE_parse_boot_argn("awdl_own", (void *)(uintptr_t)&bcm_awdl_own, sizeof(bcm_awdl_own));
	/* awdl_wide=N: what is announced of the radio (awdl.h). 1, the usual: 80 MHz, which it is set to; 0: 20 MHz, as it used to be. */
	awdl_wide = 1;
	(void)PE_parse_boot_argn("awdl_wide", (void *)(uintptr_t)&awdl_wide, sizeof(awdl_wide));
	(void)PE_parse_boot_argn("awdl_amsdu", &awdl_amsdu, sizeof(awdl_amsdu));
	waiting = kalloc_data(sizeof(*waiting) * WAITING, Z_WAITOK | Z_ZERO);
	if (waiting != NULL && kernel_thread_start(radio_runs, NULL, &thread) == KERN_SUCCESS) {
		thread_set_thread_name(thread, "wifi-awdl");
		thread_deallocate(thread);
	}
}
