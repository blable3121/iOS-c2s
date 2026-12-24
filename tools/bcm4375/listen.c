/*
 * What this port adds to the program of the BCM4375B1's own processor (18.41.117, the Galaxy Note20's): the frames of a
 * channel as they are heard, given to the kernel, and a frame sent as it is. AirDrop's own link needs both, and Broadcom's
 * program has neither. mkpatch.py makes drivers/board/bcm4375_listen.h of it; board/bcm4375.c puts it over the program in the
 * chip's memory, with awdl=N alone.
 *
 * It lies where the program had what it writes down when its radio's microcode has died (wlc_dump_ucode_fatal, 868 bytes):
 * nothing else has to move. That function is now the one instruction at the top.
 *
 * Which of the program's functions do what, and where a program near this one (18.41.8.9) keeps what, was found out by nexmon
 * (github.com/seemoo-lab/nexmon); this program's places by comparing the two. No code of theirs is here.
 */
typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned int u32;
typedef signed char s8;

#define MAGIC           0x4e53494cu     /* "LISN" */
#define ASK_HEAR        0x613           /* two words: 0 or 2, and which radio: 0 the one asked, 1 the other */
#define ASK_SEND        0x614           /* four words: which radio, the rate, 0, the frame's length; then the frame */
#define ASK_OTHER       0x615           /* a request of the program's for the other radio: its number, then what goes with it */
#define ROOM            204             /* before a frame that is to be sent, for the headers it gets */

struct packet { u32 a, b; u8 *data; u16 length, c; u8 d[0x44]; u16 used; };
struct device { char name[16]; u32 id, flags; struct calls *calls; void *own; struct device *next, *chained; };
struct calls { void *probe, *open, *close; int (*send)(struct device *from, struct device *to, struct packet *p); };
struct radio;

/* the program's own (listen.ld) */
int pass(void *rssi, const u8 *status, void *x);
int allowed(struct radio *r, u32 command, u32 *words, u32 length);
void *okc_attach(struct radio *r);
struct packet *packet_get(void *osh, u32 length);
void packet_free(void *osh, struct packet *p, int sent);
void copy(void *to, const void *from, u32 length);
void send_control(struct radio *r, struct packet *p, void *queue, void *peer, u32 fifo, u32 rate, u32 only_queued);
void *zeroed(u32 size);
void trim(void *osh, struct packet *p, u32 length, u32 kind);
void clock64(struct radio *r, const u8 *status, u32 *high, u32 *low);
int noise(void *phy);
u32 channel(u32 spec);
struct radio *other(struct radio *r);
void set_hearing(struct radio *r, u32 how);
int request(struct radio *r, u32 command, void *with, u32 length, void *interface);

#define WORD(base, at)  (*(u32 *)((u8 *)(base) + (at)))
#define POINTER(base, at) (*(void **)((u8 *)(base) + (at)))
#define PUBLIC(r)       POINTER(r, 0x000)
#define OSH(r)          POINTER(r, 0x004)
#define WL(r)           POINTER(r, 0x008)
#define PHY(r)          POINTER(r, 0x02c)
#define BAND(r)         POINTER(r, 0x030)
#define HEARING(r)      WORD(r, 0x168)
#define QUEUE(r)        POINTER(r, 0x370)
#define HEARING_INFO(r) POINTER(r, 0x48c)

/* A frame as it was heard. Before it 32 bytes of ours, and in them where it begins: the kernel's struct bcm_heard. */
__attribute__((used)) void
heard(struct packet *p, struct radio *r, const u8 *status)
{
	struct device *device = POINTER(WL(r), 0x10);
	const u16 spec = *(const u16 *)(status + 36);
	u32 more = 6, *say;

	if ((status[16] & 1) == 0) {
		trim(OSH(r), p, 4, 1);          /* the check sum */
	}
	if (p->length == 6 || p->length == 8) {
		more = p->length == 6 ? 4 : 2;
		p->data += p->length;
		p->length = 0;
		p->used += 4;
	}
	p->data -= 32;
	p->length += 32;
	say = (u32 *)p->data;
	say[0] = MAGIC;
	say[1] = (32 + more) | channel(spec) << 8 | (u32)status[4] << 16 | (u32)(noise(PHY(r)) & 0xff) << 24;
	clock64(r, status, &say[3], &say[2]);
	say[4] = spec | (u32)p->length << 16;
	say[5] = *(const u32 *)(status + 12);
	device->chained->calls->send(device, device->chained, p);
}

/* Beside every other thing one radio is made of: what its hearing keeps. */
__attribute__((used)) void *
attach(struct radio *r)
{
	u32 *info = zeroed(32);

	if (info != 0) {
		info[0] = (u32)r;
		info[2] = (u32)zeroed(32);
		info[7] = (u32)zeroed(12);
		HEARING_INFO(r) = info;
		((u8 *)PUBLIC(r))[0x179] = 1;
	}
	return okc_attach(r);
}

/* Before each request of the kernel's: 0: the program goes on with it, 1: done. */
__attribute__((used)) int
asked(struct radio *r, u32 command, u32 *words, u32 length)
{
	if (command == ASK_OTHER) {
		const int error = request(other(r), words[0], words + 1, length - 4, 0);

		return error != 0 ? error : 1;          /* (what it answers lies where what went with it did) */
	}
	if (command != ASK_HEAR && command != ASK_SEND) {
		return allowed(r, command, words, length);
	}
	if (words[0 + (command == ASK_HEAR)] != 0) {
		r = other(r);
	}
	if (command == ASK_HEAR) {
		/* (how much of a frame is copied, in words: few, and the rest stays where the kernel wants it) */
		WORD(POINTER(PUBLIC(r), 0x20), 0xf4) = words[0] != 0 ? 2 : 17;
		set_hearing(r, words[0]);
	} else {
		struct packet *p = packet_get(OSH(r), words[3] + ROOM);

		if (p == 0) {
			return -27;                     /* no memory */
		}
		p->data += ROOM;
		p->length -= ROOM;
		copy(p->data, words + 4, words[3]);
		send_control(r, p, QUEUE(r), POINTER(BAND(r), 0x14), 0, words[1], 0);
	}
	return 1;
}

/* Where each received frame's strength is worked out (r4 the frame, r5 the radio, r6 its status). */
__asm__(
".section .text.a_top, \"ax\"\n"
".thumb_func\n.globl top\ntop:\n"
"	bx	lr\n"
".thumb_func\n.globl received\nreceived:\n"
"	push	{r3, lr}\n"
"	bl	pass\n"
"	pop.w	{r3, lr}\n"
"	ldr.w	r0, [r5, #0x168]\n"
"	cmp	r0, #2\n"
"	it	ne\n"
"	bxne	lr\n"
"	mov	r0, r4\n"
"	mov	r1, r5\n"
"	mov	r2, r6\n"
"	bl	heard\n"
"	b.w	received_end\n"
);
