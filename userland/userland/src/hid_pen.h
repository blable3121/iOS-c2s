/*
 * The pen (HAKIOS_PEN_*: board/exynos_pen.c), made what an Apple Pencil is to Darwin: a stylus' event with its pressure and how
 * it is held, on the touch screen's own service; UIKit makes a UITouch of type pencil of it, and PencilKit draws with it.
 * While it is near the glass fingers are the hand that holds it: those down are lifted and no new one is taken.
 * Whether it is in its slot is told as the state of the Darwin notification com.hakios.pen (1 in the phone, 2 out), for
 * components/pen in SpringBoard. Part of inject.c and inject26.c.
 */
extern IOHIDEventRef IOHIDEventCreateDigitizerStylusEventWithPolarOrientation(CFAllocatorRef allocator, uint64_t time,
    uint32_t index, uint32_t identity, uint32_t event_mask, uint32_t button_mask, double x, double y, double z,
    double tip_pressure, double barrel_pressure, double twist, double altitude, double azimuth, Boolean range, Boolean touch,
    uint32_t options);

#define DIGITIZER_ATTRIBUTE             0x40    /* event mask: pressure, tilt */
#define PEN_INDEX                       12
#define PEN_IDENTITY                    13

static bool pen_near;

static void
send_pen(IOHIDServiceClientRef screen, const struct hakios_touch *t)
{
	const double x = t->x / 65535.0, y = t->y / 65535.0;
	/* two angles from upright, right and down, made one -- UIKit takes it from pi/2 for its altitudeAngle -- and where its end points */
	const double right = tan(HAKIOS_PEN_TILT_X(t->finger) * M_PI / 180), down = tan(HAKIOS_PEN_TILT_Y(t->finger) * M_PI / 180);
	const double altitude = atan(hypot(right, down));
	const double azimuth = right != 0 || down != 0 ? atan2(down, right) : 0;
	const bool touching = t->type != HAKIOS_PEN_UP;
	const uint32_t change = t->type == HAKIOS_PEN_MOVE ? DIGITIZER_POSITION | DIGITIZER_ATTRIBUTE :
	    DIGITIZER_RANGE | DIGITIZER_TOUCH;
	IOHIDEventRef hand, pen;

	pthread_mutex_lock(&touch_lock);
	hand = IOHIDEventCreateDigitizerEvent(NULL, t->time, DIGITIZER_HAND, 0, 0, change & ~DIGITIZER_RANGE, 0, x, y, 0, 0, 0, 0,
	    touching, touching, 0);
	IOHIDEventSetIntegerValue(hand, FIELD_DIGITIZER_DISPLAY_INTEGRATED, 1);
	IOHIDEventSetIntegerValue(hand, FIELD_IS_BUILT_IN, 1);
	pen = IOHIDEventCreateDigitizerStylusEventWithPolarOrientation(NULL, t->time, PEN_INDEX, PEN_IDENTITY, change, 0, x, y, 0,
	    touching ? HAKIOS_PEN_PRESSURE(t->finger) / 4095.0 : 0, 0, 0, altitude, azimuth, touching, touching, 0);
	/* TRIAL */
	const unsigned variant = t->finger >> 12 & 3;
	if (variant == 2 || variant == 3) {
		CFRelease(pen);
		pen = variant == 2 ? IOHIDEventCreateDigitizerFingerEvent(NULL, t->time, 1, 2, change, x, y, 0, touching, 0, touching, touching, 0) :
		    IOHIDEventCreateDigitizerStylusEventWithPolarOrientation(NULL, t->time, 1, 2, change, 0, x, y, 0,
		    touching ? HAKIOS_PEN_PRESSURE(t->finger) / 4095.0 : 0, 0, 0, altitude, azimuth, touching, touching, 0);
	}
	if (variant == 1 || variant == 2) {
		IOHIDEventSetIntegerValue(pen, 0xb0004, variant == 1 ? 2 : 0);
	}
	IOHIDEventSetIntegerValue(pen, FIELD_DIGITIZER_DISPLAY_INTEGRATED, 1);
	IOHIDEventAppendEvent(hand, pen, 0);
	CFRelease(pen);
	if (t->type != HAKIOS_PEN_MOVE) {
		static char text[3000];
		CFStringRef d = CFCopyDescription(hand);
		CFStringGetCString(d, text, sizeof(text), kCFStringEncodingUTF8);
		CFRelease(d);
		for (char *line = strtok(text, "\n"); line; line = strtok(NULL, "\n")) say("hakios: pen: v%u %.180s\n", variant, line);
	}
	IOHIDVirtualServiceClientDispatchEvent(screen, hand);
	CFRelease(hand);
	pthread_mutex_unlock(&touch_lock);
}

static void
pen_sample(IOHIDServiceClientRef screen, const struct hakios_touch *t)
{
	static int token = NOTIFY_TOKEN_INVALID;

	if (t->type != HAKIOS_PEN_MOVE) {
		static const char *const names[] = { "down", "move", "up", "near", "away", "out of the phone", "in the phone" };

		say("hakios: pen: %s, pressure %u, tilt %d %d\n", names[t->type - HAKIOS_PEN_DOWN], HAKIOS_PEN_PRESSURE(t->finger),
		    HAKIOS_PEN_TILT_X(t->finger), HAKIOS_PEN_TILT_Y(t->finger));
	}
	switch (t->type) {
	case HAKIOS_PEN_NEAR:
		release_all(screen, NULL);
		pen_near = true;
		break;
	case HAKIOS_PEN_AWAY:
		pen_near = false;
		break;
	case HAKIOS_PEN_OUT:
	case HAKIOS_PEN_IN:
		if (token != NOTIFY_TOKEN_INVALID || notify_register_check("com.hakios.pen", &token) == NOTIFY_STATUS_OK) {
			notify_set_state(token, t->type == HAKIOS_PEN_OUT ? 2 : 1);
			notify_post("com.hakios.pen");
		} else {
			token = NOTIFY_TOKEN_INVALID;
		}
		break;
	default:
		send_pen(screen, t);
	}
}
