/*
 * No telephony daemon to talk to (built into SpringBoard, libhakios-sb.dylib; 2026-12-28).
 *
 * There is no modem driver, so SpringBoard's connection to CommCenter ends as soon as it is made, and SpringBoard makes it
 * again a second later, for ever. Each time -[SBTelephonyManager updateSpringBoard] sets the idle timer back, as it does
 * when a call begins or ends: the screen never went dark by itself, and the main thread woke every second.
 *
 * Here the tries come further and further apart (1 s, 2 s, 4 s ... 10 minutes), and one of them is not something the user
 * did: the idle timer runs on. Calls and all else that sets it back are as they were.
 */
#define SAY_WHO "SpringBoard: no phone"
#include "../objc_replace.h"

#include <dispatch/dispatch.h>

#define TRY_LONGEST     600             /* seconds */

static void restarted(id self, SEL cmd);
static void idle_reset(id self, SEL cmd, id reason);

static void (*restarted_was)(id, SEL);
static void (*idle_reset_was)(id, SEL, id);
static const struct method telephony[] = { { "_handleTelephonyDaemonRestart", "v", (IMP)restarted, &restarted_was } };
static const struct method idle[] = { { "resetIdleTimerForReason:", "v@", (IMP)idle_reset, &idle_reset_was } };
static bool trying;                     /* (the main thread's alone) */

static void
try_again(id self, SEL cmd)
{
	trying = true;
	restarted_was(self, cmd);
	trying = false;
}

static void
restarted(id self, SEL cmd)
{
	static unsigned wait = 1;
	static bool waiting;

	if (waiting) {
		return;
	}
	if (wait == 1) {
		wait = 2;
		try_again(self, cmd);
		return;
	}
	waiting = true;
	dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)wait * NSEC_PER_SEC), dispatch_get_main_queue(), ^{
		waiting = false;
		try_again(self, cmd);           /* (SBTelephonyManager's one object lives as long as SpringBoard) */
	});
	if (wait * 2 <= TRY_LONGEST) {
		wait *= 2;
	} else if (wait != TRY_LONGEST) {
		wait = TRY_LONGEST;
		say("the telephony daemon is asked every %d s from now on", TRY_LONGEST);
	}
}

static void
idle_reset(id self, SEL cmd, id reason)
{
	if (!trying) {
		idle_reset_was(self, cmd, reason);
	}
}

__attribute__((constructor)) static void
no_phone_start(void)
{
	Class manager = objc_getClass("SBTelephonyManager"), coordinator = objc_getClass("SBIdleTimerGlobalCoordinator");

	if (manager == Nil || coordinator == Nil) {
		say("no SBTelephonyManager or SBIdleTimerGlobalCoordinator: the screen may never go dark by itself");
		return;
	}
	(void)replace(coordinator, idle, 1);
	(void)replace(manager, telephony, 1);
}
