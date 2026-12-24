/*
 * "Apple Pencil: Connected" under the island when the phone's pen is drawn from its slot, "Disconnected" when it is put back
 * (SpringBoard). Darwin has this for an iPad's pencil only, over Bluetooth. backboardd says where the pen is
 * (userland/userland/src/hid_pen.h: the Darwin notification com.hakios.pen, its state 1 in the phone, 2 out of it); where it
 * was when SpringBoard started is not news.
 */
#import <UIKit/UIKit.h>
#include <notify.h>
#include <objc/runtime.h>
#include <sys/sysctl.h>

#define SHOWN_S 2.2

static UIWindow *window;
static unsigned turn;                   /* (a newer message ends the wait of the one before it) */

static UIView *
message(BOOL out)
{
	/* (glass where this Darwin has it) */
	Class glass = NSClassFromString(@"UIGlassEffect");
	UIVisualEffect *effect = glass ? [glass new] : [UIBlurEffect effectWithStyle:UIBlurEffectStyleSystemThickMaterial];
	UIVisualEffectView *pill = [[UIVisualEffectView alloc] initWithEffect:effect];
	UIImageView *picture = [[UIImageView alloc] initWithImage:[UIImage systemImageNamed:@"applepencil"
	    withConfiguration:[UIImageSymbolConfiguration configurationWithPointSize:22 weight:UIImageSymbolWeightMedium]]];
	UILabel *name = [UILabel new], *what = [UILabel new];
	const CGFloat height = 54;
	CGFloat text;

	name.text = @"Apple Pencil";
	name.font = [UIFont systemFontOfSize:15 weight:UIFontWeightSemibold];
	name.textColor = UIColor.labelColor;
	what.text = out ? @"Connected" : @"Disconnected";
	what.font = [UIFont systemFontOfSize:13 weight:UIFontWeightRegular];
	what.textColor = UIColor.secondaryLabelColor;
	[name sizeToFit];
	[what sizeToFit];
	text = MAX(name.bounds.size.width, what.bounds.size.width);
	picture.tintColor = out ? UIColor.labelColor : UIColor.secondaryLabelColor;
	picture.contentMode = UIViewContentModeCenter;
	picture.frame = CGRectMake(14, 0, 34, height);
	name.frame = CGRectMake(56, 9, text, 18);
	what.frame = CGRectMake(56, 28, text, 16);
	pill.frame = CGRectMake(0, 0, 56 + text + 24, height);
	pill.layer.cornerRadius = height / 2;
	pill.layer.cornerCurve = kCACornerCurveContinuous;
	pill.clipsToBounds = YES;
	[pill.contentView addSubview:picture];
	[pill.contentView addSubview:name];
	[pill.contentView addSubview:what];
	return pill;
}

static void
show(BOOL out)
{
	UIWindowScene *scene = nil;
	const unsigned mine = ++turn;
	UIView *pill;
	CGFloat top;

	for (UIScene *s in UIApplication.sharedApplication.connectedScenes) {
		if ([s isKindOfClass:UIWindowScene.class] && (!scene || s.activationState == UISceneActivationStateForegroundActive)) {
			scene = (UIWindowScene *)s;
		}
	}
	if (!scene) {
		fprintf(stderr, "hakios-pen: no scene to show it in\n");
		return;
	}
	window.hidden = YES;
	window = [[UIWindow alloc] initWithWindowScene:scene];
	window.windowLevel = 100000;
	window.userInteractionEnabled = NO;
	window.backgroundColor = nil;
	window.rootViewController = [UIViewController new];
	window.rootViewController.view.backgroundColor = nil;
	pill = message(out);
	top = MAX(window.safeAreaInsets.top, 54) + 6;
	pill.center = CGPointMake(window.bounds.size.width / 2, top + pill.bounds.size.height / 2);
	[window.rootViewController.view addSubview:pill];
	window.hidden = NO;
	pill.transform = CGAffineTransformScale(CGAffineTransformMakeTranslation(0, -top - 40), 0.6, 0.6);
	[UIView animateWithDuration:0.5 delay:0 usingSpringWithDamping:0.78 initialSpringVelocity:0 options:0 animations:^{
		pill.transform = CGAffineTransformIdentity;
	} completion:nil];
	dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)(SHOWN_S * NSEC_PER_SEC)), dispatch_get_main_queue(), ^{
		if (mine != turn) {
			return;
		}
		[UIView animateWithDuration:0.35 delay:0 options:UIViewAnimationOptionCurveEaseIn animations:^{
			pill.transform = CGAffineTransformScale(CGAffineTransformMakeTranslation(0, -top - 40), 0.6, 0.6);
		} completion:^(__unused BOOL finished) {
			if (mine == turn) {
				window.hidden = YES;
				window = nil;
			}
		}];
	});
	fprintf(stderr, "hakios-pen: said to be %s\n", out ? "connected" : "disconnected");
}

/* boot-arg pen_say=1: a line for each touch SpringBoard is given that begins or ends, with its type (2: a pencil's) */
static void (*apple_send_event)(id self, SEL selector, UIEvent *event);

static void
say_event(id self, SEL selector, UIEvent *event)
{
	for (UITouch *t in event.allTouches) {
		if (t.phase != UITouchPhaseStationary && t.phase != UITouchPhaseMoved) {
			fprintf(stderr, "hakios-pen: a touch of type %ld, phase %ld, force %.2f of %.2f, altitude %.2f, in %s, %lu recognizers\n",
			    (long)t.type, (long)t.phase, t.force, t.maximumPossibleForce, t.altitudeAngle,
			    t.view ? class_getName(t.view.class) : "nothing", (unsigned long)t.gestureRecognizers.count);
		}
	}
	apple_send_event(self, selector, event);
}

__attribute__((constructor)) static void
pen_start(void)
{
	char arguments[1024] = "";
	size_t size = sizeof(arguments) - 1;

	if (sysctlbyname("kern.bootargs", arguments, &size, NULL, 0) == 0 && strstr(arguments, "pen_say=1")) {
		Method send = class_getInstanceMethod(UIApplication.class, @selector(sendEvent:));

		apple_send_event = (void (*)(id, SEL, UIEvent *))method_setImplementation(send, (IMP)say_event);
	}
	static uint64_t was;
	static int token;

	if (notify_register_dispatch("com.hakios.pen", &token, dispatch_get_main_queue(), ^(int t) {
		uint64_t is = 0;

		notify_get_state(t, &is);
		if (was != 0 && is != 0 && is != was) {
			show(is == 2);
		}
		was = is != 0 ? is : was;
	}) == NOTIFY_STATUS_OK) {
		notify_get_state(token, &was);
	}
}
