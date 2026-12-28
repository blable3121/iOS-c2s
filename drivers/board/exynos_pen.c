/*
 * The S Pen of the Galaxy Note20 Ultra: a Wacom W9020 behind the screen (pen=1). It is a chip and a bus of its own, beside
 * the touch screen's. (Facts: the phone's device tree and what the open kernel's drivers/input/wacom does with the chip.)
 *
 *   bus        I2C 0x56 on gpm12-0 (clock) and gpm13-0 (data), driven by hand (board/i2c_gpio.h)
 *   attention  gpa2-2, low while a report waits, GIC SPI 18
 *   the slot   gpa3-2, high while the pen is in the phone; both edges are interrupts, GIC SPI 26
 *   its power  LDO27 of the main power chip, 3.2 V (the device tree's), nobody else's: off when the phone's own boot loader
 *              is done, switched on here and left on
 *
 * A read gives sixteen bytes: the kind in the low four bits of the first (1: a position), then x, y, pressure (twelve
 * bits), height over the glass and tilt; behind them fifteen more with the ranges and the firmware's version. x is the long side,
 * from the bottom; y the short one. Positions come some hundred times a second while the pen is near and not at all otherwise.
 *
 * What it tells goes to /dev/hakios-touch as HAKIOS_PEN_* (sys/board/input.h). With the screen off the chip is told to watch the
 * slot only.
 *
 *   pen=1              the driver
 *   pen_say=1          ... and a line for each touch that ends and begins: how long, how far
 *   kern.hakios.pen    0 no pen here, 1 it is in the phone, 2 it is out
 */
#include <sys/param.h>
#include <sys/sysctl.h>
#include <kern/clock.h>
#include <kern/sched_prim.h>
#include <kern/thread.h>
#include <libkern/libkern.h>
#include <mach/mach_types.h>
#include <pexpert/pexpert.h>
#include <sys/board/input.h>
#include <sys/systm.h>

#include "board.h"
#include "kernel.h"
#include "log.h"
#include "mmio.h"
#define I2C_GPIO_OWN_PINS
#define I2C_GPIO_HALF_US        1
#define I2C_GPIO_STRETCH_US     5000
#include "exynos_pins.h"
#include "exynos_power.h"

extern kern_return_t gic_v3_spi_attach(uint32_t intid, bool edge, void (*handler)(void *context, uint32_t intid), void *context);
void hakios_pen_init(void);
void hakios_pen_dark(bool is);

#define ATTENTION               EXYNOS_PIN(PINS_ALIVE, 0x40, 2)
#define SLOT                    EXYNOS_PIN(PINS_ALIVE, 0x60, 2)
#define EINT_OF(pin)            (((pin) >> 9 & 7) * 8 + PIN_OF(pin))    /* its number among the block's, and its GIC SPI */
#define EINT_KIND(pin)          (exynos_pins[PINS_ALIVE] + 0x700 + ((pin) >> 9 & 7) * 4)        /* four bits a pin */
#define EINT_MASK(pin)          (exynos_pins[PINS_ALIVE] + 0x900 + ((pin) >> 9 & 7) * 4)        /* a bit a pin */
#define EINT_PENDING(pin)       (exynos_pins[PINS_ALIVE] + 0xa00 + ((pin) >> 9 & 7) * 4)        /* ... written 1 to clear */
#define KIND_LOW                0u
#define KIND_BOTH_EDGES         4u

#define PEN_ADDRESS             0x56
#define REPORT                  16
#define ABOUT                   15              /* behind a report: the header 0x0f, then what the chip is */
#define CMD_WATCH_END           0x2d            /* out of the watch of the slot */
#define CMD_WATCH_SLOT          0x3b
#define CMD_STOP                0x30
#define CMD_START               0x31
#define PACKET_POSITION         1
#define IN_REACH                0x80
#define RUBBER                  0x40
#define BUTTON                  0x20
#define PRESSED                 0x10

static struct i2c_gpio bus = { .scl = EXYNOS_PIN(PINS_CMGP, 12 * 0x20, 0), .sda = EXYNOS_PIN(PINS_CMGP, 13 * 0x20, 0) };
static uint32_t most_x = 15811, most_y = 7373;
static volatile bool dark;
static bool resting, attached;
static bool near, pressed;
static uint32_t last_x, last_y;
static int slot = -1;                           /* the last said: 1 in, 0 out */
static int pen_state;
static int wake;
static uint32_t failed;
static uint32_t say_all;                        /* pen_say=1 */
static uint64_t report_at, down_at, up_at;      /* us, of say_all's lines */
static uint32_t up_x, up_y, longest_us, reports;

static bool
bus_take(void)
{
	unsigned clocks;

	return i2c_gpio_take(&bus) || i2c_gpio_unwedge(&bus, &clocks);
}

static bool
pen_read(uint8_t *to, unsigned length)
{
	bool there;

	if (!bus_take()) {
		return false;
	}
	i2c_gpio_start(&bus);
	there = i2c_gpio_write(&bus, PEN_ADDRESS << 1 | 1);
	for (unsigned i = 0; there && i < length; i++) {
		to[i] = i2c_gpio_read(&bus, i + 1 < length);
	}
	i2c_gpio_stop(&bus);
	i2c_gpio_give_back(&bus);
	return there;
}

static bool
pen_command(uint8_t command)
{
	bool there;

	if (!bus_take()) {
		return false;
	}
	i2c_gpio_start(&bus);
	there = i2c_gpio_write(&bus, PEN_ADDRESS << 1) && i2c_gpio_write(&bus, command);
	i2c_gpio_stop(&bus);
	i2c_gpio_give_back(&bus);
	return there;
}

static uint64_t
pen_us(void)
{
	clock_sec_t s;
	clock_usec_t us;

	clock_get_system_microtime(&s, &us);
	return (uint64_t)s * USEC_PER_SEC + us;
}

/* (WHY: the first byte of the report that ended it, or 0x100: none came) */
static void
say_up(uint32_t why)
{
	if (say_all) {
		up_at = pen_us();
		up_x = last_x;
		up_y = last_y;
		hakios_say("pen: up (%#x) after %u ms, %u reports, at most %u us between two, %u us since the last\n", why,
		    (uint32_t)((up_at - down_at) / 1000), reports, longest_us, (uint32_t)(up_at - report_at));
	}
}

static void
pen_away(uint32_t why)
{
	if (pressed) {
		say_up(why);
		pressed = false;
		hakios_touch_post(HAKIOS_PEN_UP, 0, last_x, last_y);
	}
	if (near) {
		near = false;
		hakios_touch_post(HAKIOS_PEN_AWAY, 0, last_x, last_y);
	}
}

static void
pen_report(const uint8_t *r)
{
	const uint32_t raw_x = (uint32_t)r[1] << 8 | r[2], raw_y = (uint32_t)r[3] << 8 | r[4];
	uint32_t how;

	if ((r[0] & 0xf) != PACKET_POSITION) {
		if (say_all && pressed) {
			hakios_say("pen: while it touches, a report of another kind: %02x %02x %02x %02x\n", r[0], r[1], r[2], r[3]);
		}
		return;                         /* (its answers to commands, and what it says of its own noise) */
	}
	if (!(r[0] & IN_REACH)) {
		pen_away(r[0]);
		return;
	}
	if (raw_x > most_x || raw_y > most_y) {
		return;
	}
	last_x = raw_y * 65535 / most_y;
	last_y = (most_x - raw_x) * 65535 / most_x;
	how = ((uint32_t)(r[5] & 0xf) << 8 | r[6]) | (r[0] & BUTTON ? HAKIOS_PEN_BUTTON : 0) | (r[0] & RUBBER ? HAKIOS_PEN_RUBBER : 0) |
	    (uint32_t)r[9] << 16 | (uint32_t)(uint8_t)-(int8_t)r[8] << 24;
	if (!near) {
		near = true;
		hakios_touch_post(HAKIOS_PEN_NEAR, how, last_x, last_y);
	}
	if (say_all) {
		const uint64_t now = pen_us();

		if (pressed) {
			reports++;
			longest_us = MAX(longest_us, (uint32_t)(now - report_at));
		} else if (r[0] & PRESSED) {
			hakios_say("pen: down %u ms after the last up, %d %d from it\n", (uint32_t)((now - up_at) / 1000),
			    ((int)last_x - (int)up_x) * 414 / 65536, ((int)last_y - (int)up_y) * 896 / 65536);
			down_at = now;
			longest_us = reports = 0;
		}
		report_at = now;
	}
	if (r[0] & PRESSED) {
		hakios_touch_post(pressed ? HAKIOS_PEN_MOVE : HAKIOS_PEN_DOWN, how, last_x, last_y);
		pressed = true;
	} else if (pressed) {
		say_up(r[0]);
		pressed = false;
		hakios_touch_post(HAKIOS_PEN_UP, how, last_x, last_y);
	}
}

static void
slot_look(void)
{
	const int is = exynos_pin_level(SLOT);

	if (is == slot) {
		return;
	}
	slot = is;
	pen_state = is ? 1 : 2;
	hakios_say("pen: %s the phone\n", is ? "in" : "out of");
	if (is) {
		pen_away(0x100);
	}
	hakios_touch_post(is ? HAKIOS_PEN_IN : HAKIOS_PEN_OUT, 0, 0, 0);
}

/* ---- the two pins as interrupts: masked when they come, let in again once the thread has looked (as sec_ts.c does) ---- */

static void
pen_interrupt(void *pin, __unused uint32_t intid)
{
	const unsigned p = (unsigned)(uintptr_t)pin;

	exynos_pins_change(EINT_MASK(p), 0, 1u << PIN_OF(p));
	wr(EINT_PENDING(p), 1u << PIN_OF(p));
	thread_wakeup((event_t)&wake);
}

static bool
pen_attach(unsigned pin, uint32_t kind)
{
	exynos_pins_change(EINT_MASK(pin), 0, 1u << PIN_OF(pin));
	exynos_pins_change(EINT_KIND(pin), 0xfu << (PIN_OF(pin) * 4), kind << (PIN_OF(pin) * 4));
	exynos_pin_function(pin, PIN_INTERRUPT);
	wr(EINT_PENDING(pin), 1u << PIN_OF(pin));
	return gic_v3_spi_attach(32 + EINT_OF(pin), false, pen_interrupt, (void *)(uintptr_t)pin) == KERN_SUCCESS;
}

static void
pen_let_in(unsigned pin)
{
	exynos_pins_change(EINT_MASK(pin), 1u << PIN_OF(pin), 0);
}

void
hakios_pen_dark(bool is)
{
	dark = is;
	thread_wakeup((event_t)&wake);
}

/* (and while it is in the phone: the chip sees it there as a pen held near, and said so without end. Reading that took a
 * core 3 to 12 seconds of every minute with the display on) */
static void
rest_as_told(void)
{
	const bool to = dark || slot == 1;
	bool done;

	if (to == resting) {
		return;
	}
	if (to) {
		pen_away(0x100);
		done = pen_command(CMD_WATCH_SLOT);
	} else {
		done = pen_command(CMD_WATCH_END);
		sleep_ms(50);
		done &= pen_command(CMD_STOP);
		sleep_ms(50);
		done &= pen_command(CMD_START);
	}
	if (done) {
		resting = to;
	}
}

#define LOOK_ANYWAY_MS          1000
#define LOOK_MS                 8               /* ... with no interrupt to be had */
#define AT_ONCE                 64              /* reports read before anything else is looked at */
#define AWAY_MS                 300             /* near and nothing said for so long: it is gone */

#define SUPPLY                  0x160           /* the main power chip's LDO27: 7-6 when it is on (3: always), 5-0 its voltage */
#define SUPPLY_ON               0xc0u
#define SUPPLY_3V2              0x38u           /* 1.8 V and 56 steps of 25 mV */

static void
supply_on(void)
{
	uint32_t is = 0;

	if (!hakios_exynos_power_read(SUPPLY, &is)) {
		hakios_say("pen: the power chip does not answer\n");
		return;
	}
	if ((is & 0xff) != (SUPPLY_ON | SUPPLY_3V2)) {
		(void)hakios_exynos_power_write(SUPPLY, SUPPLY_ON | SUPPLY_3V2);
		hakios_say("pen: its supply was %#x, now 3.2 V\n", is & 0xff);
		sleep_ms(200);
	}
}

static void
pen_thread(__unused void *argument, __unused wait_result_t result)
{
	uint8_t r[REPORT + ABOUT];
	const uint8_t *a = r + REPORT;
	bool there = false;
	unsigned quiet = 0;

	if (exynos_pins_map()) {
		exynos_pin_function(ATTENTION, PIN_INPUT);
		exynos_pin_function(SLOT, PIN_INPUT);
		for (unsigned i = 0; i < 5 && !there; i++) {
			supply_on();
			there = pen_read(r, sizeof(r)) && a[0] == 0x0f;
			if (!there) {
				sleep_ms(100);
			}
		}
	}
	if (!there) {
		hakios_say("pen: its chip does not answer: no pen in this run\n");
		thread_terminate(current_thread());
		return;
	}
	if ((a[1] | a[2]) != 0 && (a[3] | a[4]) != 0) {
		most_x = (uint32_t)a[1] << 8 | a[2];
		most_y = (uint32_t)a[3] << 8 | a[4];
	}
	attached = pen_attach(ATTENTION, KIND_LOW) & pen_attach(SLOT, KIND_BOTH_EDGES);
	hakios_say("pen: a W90%02x with firmware %02x%02x, %u x %u, pressure to %u; %s\n", a[9] == 0x44 ? 0x20 : a[9], a[7], a[8], most_x,
	    most_y, (uint32_t)a[5] << 8 | a[6], attached ? "by its interrupts" : "looked at only: its interrupts are not to be had");
	for (;;) {
		unsigned n = 0;

		slot_look();
		rest_as_told();
		/* (while it only watches its slot it holds the line low for good, and has nothing to say that the slot's own pin does not:
		 * read all the same, it kept a core busy for as long as the display was off) */
		for (; !resting && !exynos_pin_level(ATTENTION) && n < AT_ONCE; n++) {
			quiet = 0;
			if (pen_read(r, REPORT + 1)) {
				failed = 0;
				pen_report(r);
			} else if (++failed >= 5) {
				/* (a line that stays low and a chip that does not answer: not looked at all the time) */
				hakios_say("pen: its chip has stopped answering\n");
				pen_away(0x100);
				sleep_ms(5000);
				failed = 0;
			}
		}
		if (n == AT_ONCE) {
			sleep_ms(LOOK_MS);              /* (more than any pen writes: the line is stuck) */
		}
		assert_wait_timeout((event_t)&wake, THREAD_UNINT, !attached ? LOOK_MS : near ? AWAY_MS : LOOK_ANYWAY_MS, NSEC_PER_MSEC);
		if (attached) {
			if (!resting) {
				pen_let_in(ATTENTION);
			}
			pen_let_in(SLOT);
		}
		if (thread_block(THREAD_CONTINUE_NULL) == THREAD_TIMED_OUT && near && (attached || (quiet += LOOK_MS) >= AWAY_MS)) {
			pen_away(0x100);
		}
	}
}

SYSCTL_DECL(_kern_hakios);
SYSCTL_INT(_kern_hakios, OID_AUTO, pen, CTLFLAG_RD | CTLFLAG_LOCKED, &pen_state, 0, "the pen: 0 none, 1 in the phone, 2 out of it");

void
hakios_pen_init(void)
{
	uint32_t on = 0;
	thread_t thread;

	if (!PE_parse_boot_argn("pen", &on, sizeof(on)) || on == 0) {
		return;
	}
	(void)PE_parse_boot_argn("pen_say", &say_all, sizeof(say_all));
	if (kernel_thread_start(pen_thread, NULL, &thread) == KERN_SUCCESS) {
		thread_set_thread_name(thread, "hakios pen");
		thread_deallocate(thread);
	}
}
