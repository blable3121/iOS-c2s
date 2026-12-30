/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * What a neighbour has to know before it can call us, told to it without being asked (board/awdl0.c).
 *
 * iOS announces AirDrop's service (_airdrop._tcp) with the name of its host alone; the host's address went out when awdl0 came up,
 * mostly long before the neighbour was there. A Galaxy's Quick Share does not ask for it: it knew the service, and only once in four
 * runs also the address. So the address (AAAA) is put into every packet of iOS' that names the host, the last announcement of AirDrop's
 * is kept to be said again to who comes later, and with it goes a neighbour advertisement: whose link address the IPv6 address has.
 * The IPv6 address is the one iOS sends from: it is not made of the link address (seen on 27.2).
 *
 * Ethernet frames of awdl0's, before its address is translated. No calls to the system (workbench/awdl_tell_test.c runs it).
 */
#ifndef AWDL_TELL_H
#define AWDL_TELL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define TELL_DNS        62u             /* Ethernet, IPv6 and UDP before it */
#define TELL_NAME       256u            /* a name as it is on the wire, not shortened */
#define TELL_AAAA       26u             /* a record without its name: type, class, time, length, address */

struct awdl_tell {
	uint8_t last[1500];             /* AirDrop's last announcement, whole */
	size_t length;                  /* 0: there is none, or it was taken back */
	uint8_t address[16];            /* the link-local address awdl0 sends from; all zeros: not seen yet */
};

static inline unsigned
tell_16(const uint8_t *p)
{
	return (unsigned)p[0] << 8 | p[1];
}

static inline void
tell_put16(uint8_t *p, unsigned v)
{
	p[0] = (uint8_t)(v >> 8);
	p[1] = (uint8_t)v;
}

/* The sum of an IPv6 packet's payload of N bytes, with the addresses and the protocol before it; its own field must be 0. */
static inline unsigned
tell_sum(const uint8_t *ip, size_t n)
{
	uint32_t sum = (uint32_t)n + ip[6];

	for (size_t i = 8; i < 40 + n; i += 2) {
		sum += (uint32_t)ip[i] << 8 | (i + 1 < 40 + n ? ip[i + 1] : 0);
	}
	while (sum >> 16) {
		sum = (sum & 0xffff) + (sum >> 16);
	}
	return ~sum & 0xffff;
}

/*
 * The name at AT of the message D of N bytes, written out into NAME. Returns where what follows it begins, 0 when it is not one.
 */
static inline size_t
tell_name(const uint8_t *d, size_t n, size_t at, uint8_t name[TELL_NAME], size_t *length)
{
	size_t after = 0, w = 0;

	for (unsigned jumps = 0; at < n; ) {
		const uint8_t l = d[at];

		if (l >= 0xc0) {
			if (at + 2 > n || ++jumps > 16) {
				return 0;
			}
			after = after != 0 ? after : at + 2;
			at = tell_16(d + at) & 0x3fff;
			continue;
		}
		if (l > 63 || at + 1 + l > n || w + 1 + l > TELL_NAME) {
			return 0;
		}
		memcpy(name + w, d + at, 1u + l);
		w += 1u + l;
		at += 1u + l;
		if (l == 0) {
			*length = w;
			return after != 0 ? after : at;
		}
	}
	return 0;
}

/*
 * A frame that is about to leave awdl0, with ROOM bytes for it. An mDNS answer that names a service's host without its address gets
 * it; AirDrop's is kept in T if it is for everybody, or forgotten when it says goodbye. Returns the frame's length.
 */
static inline size_t
awdl_tell_out(struct awdl_tell *t, uint8_t *f, size_t length, size_t room)
{
	static const uint8_t airdrop[] = "\x08_airdrop\x04_tcp\x05local";     /* (the 0 behind it is the root) */
	uint8_t name[TELL_NAME], host[TELL_NAME];
	uint8_t *ip = f + 14, *udp = f + 54, *d = f + TELL_DNS;
	size_t n, at = 12, name_length = 0, host_length = 0;
	bool addressed = false, ours = false, goodbye = false;
	unsigned records;

	if (length >= 54 && tell_16(f + 12) == 0x86dd && ip[8] == 0xfe && (ip[9] & 0xc0) == 0x80) {
		memcpy(t->address, ip + 8, 16);
	}
	if (length < TELL_DNS + 12 || tell_16(f + 12) != 0x86dd || ip[6] != 17 || tell_16(udp) != 5353 || tell_16(udp + 2) != 5353 ||
	    (d[2] & 0x80) == 0 || tell_16(udp + 4) != length - 54 || tell_16(ip + 4) != length - 54) {
		return length;
	}
	n = length - TELL_DNS;
	for (unsigned i = tell_16(d + 4); i != 0; i--) {
		at = tell_name(d, n, at, name, &name_length);
		if (at == 0 || at + 4 > n) {
			return length;
		}
		at += 4;
	}
	records = tell_16(d + 6) + tell_16(d + 8) + tell_16(d + 10);
	for (; records != 0; records--) {
		unsigned type, bytes;
		bool alive, is_airdrop;

		at = tell_name(d, n, at, name, &name_length);
		if (at == 0 || at + 10 > n) {
			return length;
		}
		type = tell_16(d + at);
		alive = (d[at + 4] | d[at + 5] | d[at + 6] | d[at + 7]) != 0;
		bytes = tell_16(d + at + 8);
		at += 10;
		if (at + bytes > n) {
			return length;
		}
		is_airdrop = name_length >= sizeof(airdrop) && memcmp(name + name_length - sizeof(airdrop), airdrop, sizeof(airdrop)) == 0;
		if (type == 28) {
			addressed = true;
		} else if (type == 33 && alive && bytes > 6) {
			if (tell_name(d, n, at + 6, host, &host_length) == 0) {
				return length;
			}
			ours |= is_airdrop;
		}
		goodbye |= is_airdrop && !alive;
		at += bytes;
	}
	if (goodbye) {
		t->length = 0;
	}
	if (host_length != 0 && !addressed && ip[8] == 0xfe && at == n && length + host_length + TELL_AAAA <= room) {
		uint8_t *r = f + length;
		unsigned sum;

		memcpy(r, host, host_length);
		r += host_length;
		tell_put16(r, 28);
		tell_put16(r + 2, 0x8001);              /* (the only one with this name) */
		tell_put16(r + 4, 0);
		tell_put16(r + 6, 120);
		tell_put16(r + 8, 16);
		memcpy(r + 10, ip + 8, 16);
		length += host_length + TELL_AAAA;
		tell_put16(d + 10, tell_16(d + 10) + 1);
		tell_put16(udp + 4, (unsigned)(length - 54));
		tell_put16(ip + 4, (unsigned)(length - 54));
		tell_put16(udp + 6, 0);
		sum = tell_sum(ip, length - 54);
		tell_put16(udp + 6, sum != 0 ? sum : 0xffff);
	}
	if (ours && !goodbye && (f[0] & 1) != 0 && length <= sizeof(t->last)) {
		memcpy(t->last, f, length);
		t->length = length;
	}
	return length;
}

/* "This address is mine", to everybody (RFC 4861, 7.2.6): F has 86 bytes. 0: our address is not known yet. */
static inline size_t
awdl_tell_neighbour(const struct awdl_tell *t, uint8_t f[86], const uint8_t mac[6])
{
	uint8_t *ip = f + 14, *icmp = f + 54;

	if (t->address[0] == 0) {
		return 0;
	}
	memset(f, 0, 86);
	memcpy(f, "\x33\x33\x00\x00\x00\x01", 6);
	memcpy(f + 6, mac, 6);
	tell_put16(f + 12, 0x86dd);
	ip[0] = 0x60;
	tell_put16(ip + 4, 32);
	ip[6] = 58;
	ip[7] = 255;
	memcpy(ip + 8, t->address, 16);
	ip[24] = 0xff;
	ip[25] = 2;
	ip[39] = 1;
	icmp[0] = 136;
	icmp[4] = 0x20;                         /* (in place of what was known) */
	memcpy(icmp + 8, t->address, 16);
	icmp[24] = 2;                           /* the link address, 8 bytes with these two */
	icmp[25] = 1;
	memcpy(icmp + 26, mac, 6);
	tell_put16(icmp + 2, tell_sum(ip, 32));
	return 86;
}

/*
 * "Who has this address?" (RFC 4861, 4.3) for the neighbour's own link-local address: it has to answer us alone, which shows whether
 * we hear what is sent to us alone, and it notes our link address from the question. F has 86 bytes. 0: our address is not known yet.
 */
static inline size_t
awdl_tell_ask(const struct awdl_tell *t, uint8_t f[86], const uint8_t mac[6], const uint8_t whose[16])
{
	uint8_t *ip = f + 14, *icmp = f + 54;

	if (t->address[0] == 0 || whose[0] != 0xfe) {
		return 0;
	}
	memset(f, 0, 86);
	memcpy(f, "\x33\x33\xff", 3);
	memcpy(f + 3, whose + 13, 3);
	memcpy(f + 6, mac, 6);
	tell_put16(f + 12, 0x86dd);
	ip[0] = 0x60;
	tell_put16(ip + 4, 32);
	ip[6] = 58;
	ip[7] = 255;
	memcpy(ip + 8, t->address, 16);
	memcpy(ip + 24, "\xff\x02\0\0\0\0\0\0\0\0\0\x01\xff", 13);
	memcpy(ip + 37, whose + 13, 3);
	icmp[0] = 135;
	memcpy(icmp + 8, whose, 16);
	icmp[24] = 1;
	icmp[25] = 1;
	memcpy(icmp + 26, mac, 6);
	tell_put16(icmp + 2, tell_sum(ip, 32));
	return 86;
}

/* What a frame for us is: 1, a neighbour's answer to that; 2, a packet of TCP; 0, something else, or for everybody. */
static inline int
awdl_tell_heard(const uint8_t *f, size_t length)
{
	if (length < 62 || (f[0] & 1) != 0 || tell_16(f + 12) != 0x86dd) {
		return 0;
	}
	return f[20] == 58 && f[54] == 136 ? 1 : f[20] == 6 ? 2 : 0;
}

#endif /* AWDL_TELL_H */
