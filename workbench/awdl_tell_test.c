/*
 * What a neighbour is told without asking (drivers/board/awdl_tell.h): the address put into AirDrop's announcement, the announcement
 * kept and forgotten, packets that are left alone, and the neighbour advertisement. The sums are checked by another way of adding.
 */
#include <stdio.h>
#include <stdlib.h>

#include "awdl_tell.h"

static int failures, checks;
#define CHECK(c, what) do { checks++; if (!(c)) { printf("FAIL: %s (%s:%d)\n", what, __FILE__, __LINE__); failures++; } } while (0)

static const uint8_t mac[6] = { 0x02, 0x11, 0x22, 0x33, 0x44, 0x55 };
/* (not made of the MAC: iOS' own is not) */
static const uint8_t address[16] = { 0xfe, 0x80, 0, 0, 0, 0, 0, 0, 0x14, 0x9a, 0x7c, 0x01, 0xd2, 0x33, 0xc2, 0x92 };
static uint8_t f[1600];
static size_t at;

static void put(const void *p, size_t n) { memcpy(f + at, p, n); at += n; }
static void put16(unsigned v) { f[at++] = (uint8_t)(v >> 8); f[at++] = (uint8_t)v; }
static void name(const char *s) { put(s, strlen(s) + 1); }

/* right when everything with the sum in it adds up to ffff */
static int
sum_right(const uint8_t *ip)
{
	unsigned n = ip[4] * 256u + ip[5], odd = 0, even = 0, all;

	for (unsigned i = 8; i < 40 + n; i++) {
		*(i & 1 ? &odd : &even) += ip[i];
	}
	all = even * 256 + odd + n + ip[6];
	while (all > 0xffff) {
		all = (all & 0xffff) + (all >> 16);
	}
	return all == 0xffff;
}

static void
begin(unsigned flags, unsigned questions, unsigned answers, unsigned more)
{
	memset(f, 0, sizeof(f));
	memcpy(f, "\x33\x33\0\0\0\xfb", 6);
	memcpy(f + 6, mac, 6);
	at = 12;
	put16(0x86dd);
	f[14] = 0x60;
	f[20] = 17;
	f[21] = 255;
	memcpy(f + 22, address, 16);
	f[38] = 0xff; f[39] = 2; f[53] = 0xfb;
	at = 54;
	put16(5353); put16(5353); put16(0); put16(0);
	put16(0); put16(flags); put16(questions); put16(answers); put16(0); put16(more);
}

static size_t
end(void)
{
	f[58] = f[18] = (uint8_t)((at - 54) >> 8);
	f[59] = f[19] = (uint8_t)(at - 54);
	return at;
}

/* AirDrop's service as iOS announces it: SRV with the host written out, its end pointing back; the PTR points at the SRV's name */
static size_t
announcement(unsigned ttl)
{
	size_t service, host;

	begin(0x8400, 0, 2, 0);
	service = at - TELL_DNS;
	name("\x0c""0123456789ab\x08_airdrop\x04_tcp\x05local");
	put16(33); put16(0x8001); put16(0); put16(ttl);
	put16(6 + 7 + 2);
	put16(0); put16(0); put16(8770);
	host = at;
	put("\x06""myhost", 7); put16(0xc000 | (unsigned)(service + 13 + 9 + 5));
	(void)host;
	put16(0xc000 | (unsigned)(service + 13)); put16(12); put16(1); put16(0); put16(ttl); put16(2); put16(0xc000 | (unsigned)service);
	return end();
}

int
main(void)
{
	static struct awdl_tell t;
	static uint8_t before[1600];
	uint8_t na[86];
	size_t n = announcement(120), m;

	CHECK(awdl_tell_neighbour(&t, na, mac) == 0, "no advertisement before the address is known");
	m = awdl_tell_out(&t, f, n, sizeof(f));
	CHECK(m == n + 14 + TELL_AAAA, "the address is added, with its name in full");
	CHECK(memcmp(f + n, "\x06myhost\x05local\0\0\x1c\x80\x01\0\0\0\x78\0\x10", 24) == 0, "it is the host's, type 28, 120 s");
	CHECK(memcmp(f + m - 16, address, 16) == 0, "it is the one the packet comes from");
	CHECK(f[TELL_DNS + 11] == 1 && f[58] * 256u + f[59] == m - 54 && f[18] * 256u + f[19] == m - 54, "the counts and lengths are right");
	CHECK(sum_right(f + 14), "the sum is right");
	CHECK(t.length == m && memcmp(t.last, f, m) == 0, "it is kept, whole");
	memcpy(before, f, m);
	CHECK(awdl_tell_out(&t, f, m, sizeof(f)) == m && memcmp(before, f, m) == 0, "a second time nothing is added");

	n = announcement(120);
	CHECK(awdl_tell_out(&t, f, n, n + 10) == n, "without room it goes as it was");
	n = announcement(0);
	CHECK(awdl_tell_out(&t, f, n, sizeof(f)) == n && t.length == 0, "a goodbye goes as it was, and nothing is kept");

	n = announcement(120);
	f[0] = 2;
	CHECK(awdl_tell_out(&t, f, n, sizeof(f)) > n && t.length == 0, "an answer to one alone has the address too, but is not kept");

	/* a question, another protocol and broken packets are left alone */
	n = announcement(120);
	f[TELL_DNS + 2] = 0;
	CHECK(awdl_tell_out(&t, f, n, sizeof(f)) == n && t.length == 0, "a question is left alone");
	n = announcement(120);
	f[20] = 6;
	CHECK(awdl_tell_out(&t, f, n, sizeof(f)) == n && t.length == 0, "TCP is left alone");
	n = announcement(120);
	f[TELL_DNS + 7] = 9;
	CHECK(awdl_tell_out(&t, f, n, sizeof(f)) == n && t.length == 0, "more records said than there are: left alone");
	begin(0x8400, 0, 1, 0);
	put16(0xc00c); put16(33); put16(1); put16(0); put16(1); put16(0);
	n = end();
	CHECK(awdl_tell_out(&t, f, n, sizeof(f)) == n, "a name that points at itself ends");
	for (n = 0; n < 80; n++) {
		(void)announcement(120);
		CHECK(awdl_tell_out(&t, f, n, sizeof(f)) == n, "a short one is left alone");
	}
	/* whatever is in it, nothing outside of it is read (run with the address sanitizer) */
	srand(1);
	for (unsigned i = 0; i < 200000; i++) {
		uint8_t *heap;

		n = announcement(120);
		for (unsigned k = rand() % 6 + 1; k != 0; k--) {
			f[TELL_DNS + (unsigned)rand() % (n - TELL_DNS)] = (uint8_t)rand();
		}
		heap = malloc(n + 60);
		memcpy(heap, f, n);
		m = awdl_tell_out(&t, heap, n, n + 60);
		if (m < n || m > n + 60) {
			CHECK(0, "a length that cannot be");
		}
		free(heap);
	}

	memcpy(t.address, address, 16);
	CHECK(awdl_tell_neighbour(&t, na, mac) == 86 && sum_right(na + 14), "the advertisement's sum is right");
	CHECK(na[54] == 136 && na[58] == 0x20 && memcmp(na + 62, address, 16) == 0 && memcmp(na + 22, address, 16) == 0, "it is of our address");
	CHECK(na[78] == 2 && na[79] == 1 && memcmp(na + 80, mac, 6) == 0, "and has our link address");

	{
		static const uint8_t whose[16] = { 0xfe, 0x80, 0, 0, 0, 0, 0, 0, 0x90, 0xe4, 0x9c, 0xff, 0xfe, 0x6a, 0x00, 0x87 };
		static const uint8_t none[16];

		CHECK(awdl_tell_ask(&t, na, mac, none) == 0, "nobody is asked when nobody was heard");
		CHECK(awdl_tell_ask(&t, na, mac, whose) == 86 && sum_right(na + 14), "the question's sum is right");
		CHECK(memcmp(na, "\x33\x33\xff\x6a\x00\x87", 6) == 0 && na[38] == 0xff && na[39] == 2 && na[49] == 1 && na[50] == 0xff &&
		    memcmp(na + 51, whose + 13, 3) == 0, "it goes to the group of that address");
		CHECK(na[54] == 135 && memcmp(na + 62, whose, 16) == 0 && na[78] == 1 && memcmp(na + 80, mac, 6) == 0, "it asks for it, and says who asks");
		CHECK(awdl_tell_heard(na, 86) == 0, "a question to a group is not an answer");
		memcpy(na, mac, 6);
		na[54] = 136;
		CHECK(awdl_tell_heard(na, 86) == 1 && awdl_tell_heard(na, 50) == 0, "an answer to us alone is");
		na[20] = 6;
		CHECK(awdl_tell_heard(na, 86) == 2, "and so is TCP");
	}

	printf("awdl_tell: %d checks, %d failed\n", checks, failures);
	return failures != 0;
}
