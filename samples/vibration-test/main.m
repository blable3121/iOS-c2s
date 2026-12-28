/*
 * Vibration Test: a button for each kind of vibration an application can ask for, and a check that needs no finger: the motor
 * buzzes while the phone lies still, and the motion sensor says whether anything moved. build.sh makes the .ipa.
 */
#import <AudioToolbox/AudioToolbox.h>
#import <CoreHaptics/CoreHaptics.h>
#import <CoreMotion/CoreMotion.h>
#import <UIKit/UIKit.h>
#include <math.h>

@interface Tester : UIViewController
@end

@implementation Tester {
	UILabel *_says;
	UIButton *_check;
	CHHapticEngine *_engine;
	CMMotionManager *_motion;
	NSOperationQueue *_queue;
	double _sum, _was[3];
	unsigned _count;
	BOOL _any;
}

- (void)say:(NSString *)text
{
	_says.text = text;
	UIAccessibilityPostNotification(UIAccessibilityAnnouncementNotification, text);
}

/* SECONDS of vibration, STRENGTH 0 to 1; false: iOS would not */
- (BOOL)buzz:(double)seconds strength:(float)strength
{
	NSError *error = nil;
	CHHapticEventParameter *how = [[CHHapticEventParameter alloc] initWithParameterID:CHHapticEventParameterIDHapticIntensity value:strength];
	CHHapticEvent *event = [[CHHapticEvent alloc] initWithEventType:CHHapticEventTypeHapticContinuous parameters:@[how] relativeTime:0 duration:seconds];
	CHHapticPattern *pattern = [[CHHapticPattern alloc] initWithEvents:@[event] parameters:@[] error:&error];

	if (_engine == nil) {
		_engine = [[CHHapticEngine alloc] initAndReturnError:&error];
	}
	if (_engine == nil || pattern == nil || ![_engine startAndReturnError:&error]) {
		[self say:[NSString stringWithFormat:@"iOS cannot start the vibration: %@", error.localizedDescription ?: @"no reason given"]];
		return NO;
	}
	id<CHHapticPatternPlayer> player = [_engine createPlayerWithPattern:pattern error:&error];
	if (player == nil || ![player startAtTime:CHHapticTimeImmediate error:&error]) {
		[self say:[NSString stringWithFormat:@"iOS cannot play the vibration: %@", error.localizedDescription ?: @"no reason given"]];
		return NO;
	}
	return YES;
}

/* How much the phone shook in the next SECONDS, in thousandths of g from one sample to the next; -1: no samples */
- (void)listen:(double)seconds then:(void (^)(double))then
{
	@synchronized (self) {
		_sum = 0;
		_count = 0;
	}
	dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)(seconds * NSEC_PER_SEC)), dispatch_get_main_queue(), ^{
		double shook;

		@synchronized (self) {
			shook = self->_count > 5 ? 1000 * sqrt(self->_sum / self->_count) : -1;
		}
		then(shook);
	});
}

- (void)heard:(CMAcceleration)a
{
	const double now[3] = { a.x, a.y, a.z };

	@synchronized (self) {
		for (int i = 0; _any && i < 3; i++) {
			_sum += (now[i] - _was[i]) * (now[i] - _was[i]);
		}
		_count += _any;
		_any = YES;
		memcpy(_was, now, sizeof(_was));
	}
}

- (void)check:(id)sender
{
	__weak Tester *me = self;

	_check.enabled = NO;
	[self say:@"Put the phone down and let go. Measuring in 2 seconds."];
	_any = NO;
	_motion.accelerometerUpdateInterval = 0.01;
	[_motion startAccelerometerUpdatesToQueue:_queue withHandler:^(CMAccelerometerData *data, NSError *error) {
		if (data != nil) {
			[me heard:data.acceleration];
		}
	}];
	dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 2 * NSEC_PER_SEC), dispatch_get_main_queue(), ^{
		[self listen:0.8 then:^(double still) {
			if (![self buzz:0.9 strength:1]) {
				[self done];
				return;
			}
			[self listen:0.9 then:^(double buzzing) {
				[self done];
				if (still < 0 || buzzing < 0) {
					[self say:@"The motion sensor gave no readings, so this check cannot tell."];
				} else {
					[self say:[NSString stringWithFormat:@"%@\nShake: %.1f while still, %.1f while buzzing (thousandths of g)",
					    buzzing > 2 * still && buzzing - still > 2 ? @"The motor moves." : @"The motor did not move the phone.", still, buzzing]];
				}
			}];
		}];
	});
}

- (void)done
{
	[_motion stopAccelerometerUpdates];
	_check.enabled = YES;
}

- (UIButton *)button:(NSString *)title does:(void (^)(void))does
{
	UIButtonConfiguration *look = [UIButtonConfiguration grayButtonConfiguration];
	UIButton *button;

	look.title = title;
	look.buttonSize = UIButtonConfigurationSizeLarge;
	button = [UIButton buttonWithConfiguration:look primaryAction:[UIAction actionWithHandler:^(UIAction *action) { does(); }]];
	return button;
}

- (UIView *)row:(NSArray<UIView *> *)views
{
	UIStackView *row = [[UIStackView alloc] initWithArrangedSubviews:views];

	row.distribution = UIStackViewDistributionFillEqually;
	row.spacing = 10;
	return row;
}

- (UILabel *)heading:(NSString *)text
{
	UILabel *label = [UILabel new];

	label.text = text;
	label.font = [UIFont preferredFontForTextStyle:UIFontTextStyleHeadline];
	label.adjustsFontForContentSizeCategory = YES;
	label.accessibilityTraits |= UIAccessibilityTraitHeader;
	return label;
}

- (UIButton *)tap:(NSString *)title style:(UIImpactFeedbackStyle)style
{
	UIImpactFeedbackGenerator *feedback = [[UIImpactFeedbackGenerator alloc] initWithStyle:style];

	return [self button:title does:^{ [feedback impactOccurred]; [self say:[title stringByAppendingString:@" tap sent"]]; }];
}

- (UIButton *)notice:(NSString *)title type:(UINotificationFeedbackType)type
{
	UINotificationFeedbackGenerator *feedback = [UINotificationFeedbackGenerator new];

	return [self button:title does:^{ [feedback notificationOccurred:type]; [self say:[title stringByAppendingString:@" sent"]]; }];
}

- (UIButton *)long:(NSString *)title strength:(float)strength
{
	return [self button:title does:^{
		if ([self buzz:0.8 strength:strength]) {
			[self say:[title stringByAppendingString:@" buzz sent, 0.8 s"]];
		}
	}];
}

- (void)viewDidLoad
{
	UIButtonConfiguration *look = [UIButtonConfiguration filledButtonConfiguration];
	UIScrollView *scroll = [UIScrollView new];
	UIStackView *all;

	[super viewDidLoad];
	self.title = @"Vibration Test";
	self.view.backgroundColor = UIColor.systemBackgroundColor;
	_motion = [CMMotionManager new];
	_queue = [NSOperationQueue new];
	_queue.maxConcurrentOperationCount = 1;

	_says = [UILabel new];
	_says.numberOfLines = 0;
	_says.font = [UIFont preferredFontForTextStyle:UIFontTextStyleBody];
	_says.adjustsFontForContentSizeCategory = YES;
	_says.text = @"Press a button and feel for it.";

	look.title = @"Check with the motion sensor";
	look.buttonSize = UIButtonConfigurationSizeLarge;
	_check = [UIButton buttonWithConfiguration:look primaryAction:nil];
	[_check addTarget:self action:@selector(check:) forControlEvents:UIControlEventTouchUpInside];

	all = [[UIStackView alloc] initWithArrangedSubviews:@[
		_says, _check,
		[self heading:@"Long"],
		[self row:@[[self long:@"Weak" strength:0.2], [self long:@"Strong" strength:1]]],
		[self button:@"Ringer vibration" does:^{ AudioServicesPlaySystemSound(kSystemSoundID_Vibrate); [self say:@"Ringer vibration sent"]; }],
		[self heading:@"Taps"],
		[self row:@[[self tap:@"Light" style:UIImpactFeedbackStyleLight], [self tap:@"Medium" style:UIImpactFeedbackStyleMedium], [self tap:@"Heavy" style:UIImpactFeedbackStyleHeavy]]],
		[self row:@[[self tap:@"Soft" style:UIImpactFeedbackStyleSoft], [self tap:@"Rigid" style:UIImpactFeedbackStyleRigid]]],
		[self heading:@"Notices"],
		[self row:@[[self notice:@"Success" type:UINotificationFeedbackTypeSuccess], [self notice:@"Error" type:UINotificationFeedbackTypeError]]],
	]];
	all.axis = UILayoutConstraintAxisVertical;
	all.spacing = 12;
	all.translatesAutoresizingMaskIntoConstraints = NO;
	scroll.translatesAutoresizingMaskIntoConstraints = NO;
	[scroll addSubview:all];
	[self.view addSubview:scroll];
	[NSLayoutConstraint activateConstraints:@[
		[scroll.topAnchor constraintEqualToAnchor:self.view.topAnchor],
		[scroll.bottomAnchor constraintEqualToAnchor:self.view.bottomAnchor],
		[scroll.leadingAnchor constraintEqualToAnchor:self.view.leadingAnchor],
		[scroll.trailingAnchor constraintEqualToAnchor:self.view.trailingAnchor],
		[all.topAnchor constraintEqualToAnchor:scroll.contentLayoutGuide.topAnchor constant:12],
		[all.bottomAnchor constraintEqualToAnchor:scroll.contentLayoutGuide.bottomAnchor constant:-20],
		[all.leadingAnchor constraintEqualToAnchor:scroll.frameLayoutGuide.leadingAnchor constant:20],
		[all.trailingAnchor constraintEqualToAnchor:scroll.frameLayoutGuide.trailingAnchor constant:-20],
	]];
}
@end

@interface Scene : UIResponder <UIWindowSceneDelegate>
@property (nonatomic, strong) UIWindow *window;
@end

@implementation Scene
- (void)scene:(UIScene *)scene willConnectToSession:(UISceneSession *)session options:(UISceneConnectionOptions *)options
{
	UINavigationController *bar = [[UINavigationController alloc] initWithRootViewController:[Tester new]];

	self.window = [[UIWindow alloc] initWithWindowScene:(UIWindowScene *)scene];
	self.window.rootViewController = bar;
	[self.window makeKeyAndVisible];
}
@end

@interface App : UIResponder <UIApplicationDelegate>
@end

@implementation App
@end

int
main(int argc, char **argv)
{
	@autoreleasepool {
		return UIApplicationMain(argc, argv, nil, NSStringFromClass([App class]));
	}
}
