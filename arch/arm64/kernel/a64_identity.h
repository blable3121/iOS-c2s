/*
 * An arm64e instruction of pointer authentication as the ARMv8.2 one that does the same without a signature -- what
 * arch/arm64/tools/pacstrip.c does to the programs we ship, for the code that comes later (a package's libraries). No calls
 * to the system (workbench/a64_identity_test.c runs it on the host).
 */
#ifndef HAKIOS_A64_IDENTITY_H
#define HAKIOS_A64_IDENTITY_H

#include <stdint.h>

#define A64_NOP         0xd503201fu
#define A64_PACIBSP     0xd503237fu     /* PACIASP is 0xd503233f; both are NOPs without the feature */

/* What stands for X, or X itself: another instruction, or one that has no form of its own (it is emulated: a64emu.c). */
static inline uint32_t
a64_identity(uint32_t x)
{
	const uint32_t rn = x >> 5 & 31;

	if ((x & 0xfffffbffu) == 0xd65f0bffu) {                                         /* RETAA, RETAB */
		return 0xd65f03c0u;
	}
	if ((x & 0xfffff800u) == 0xd71f0800u || (x & 0xfffff81fu) == 0xd61f081fu) {     /* BRAA..., BRAAZ... */
		return 0xd61f0000u | rn << 5;
	}
	if ((x & 0xfffff800u) == 0xd73f0800u || (x & 0xfffff81fu) == 0xd63f081fu) {     /* BLRAA..., BLRAAZ... */
		return 0xd63f0000u | rn << 5;
	}
	if (((x & 0xffffc000u) == 0xdac10000u && ((x & 1u << 13) == 0 || rn == 31)) ||
	    (x & 0xfffffbe0u) == 0xdac143e0u) {                                         /* PAC*, AUT*, XPACI, XPACD */
		return A64_NOP;
	}
	if ((x & 0xffe0fc00u) == 0x9ac03000u) {                                         /* PACGA: EOR */
		return 0xca000000u | (x & 0x001f03ffu);
	}
	if ((x & 0xff200400u) == 0xf8200400u) {                                         /* LDRAA, LDRAB */
		int32_t eighths = (int32_t)((x >> 12 & 0x1ff) | (x >> 13 & 0x200));

		eighths -= (eighths & 0x200) << 1;
		if ((x & 1u << 11) == 0 && eighths >= 0) {                              /* LDR, an offset */
			return 0xf9400000u | (uint32_t)eighths << 10 | (x & 0x3ff);
		}
		if (eighths >= -32 && eighths < 32) {                                   /* LDUR, or LDR with its writeback */
			return ((x & 1u << 11) != 0 ? 0xf8400c00u : 0xf8400000u) | ((uint32_t)(eighths * 8) & 0x1ff) << 12 | (x & 0x3ff);
		}
	}
	return x;
}

/*
 * A page of a program: is there arm64e code in it? Its functions begin with PACIBSP, which no compiler puts into other code;
 * then each of the instructions above is replaced. How many were.
 */
static inline unsigned
a64_identity_page(uint32_t *words, unsigned count)
{
	unsigned i, done = 0;

	for (i = 0; i < count && (words[i] & ~0x40u) != (A64_PACIBSP & ~0x40u); i++) {
	}
	if (i == count) {
		return 0;
	}
	for (i = 0; i < count; i++) {
		const uint32_t is = a64_identity(words[i]);

		if (is != words[i]) {
			words[i] = is;
			done++;
		}
	}
	return done;
}

#endif /* HAKIOS_A64_IDENTITY_H */
