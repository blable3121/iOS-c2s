/* arch/arm64/kernel/a64_identity.h: each instruction of pointer authentication against its plain one (words from clang) */
#include <stdio.h>
#include "a64_identity.h"

static const struct { uint32_t is, to; const char *what; } cases[] = {
	{ 0xd65f0bff, 0xd65f03c0, "retaa -> ret" }, { 0xd65f0fff, 0xd65f03c0, "retab -> ret" },
	{ 0xd73f0831, 0xd63f0020, "blraa x1, x17 -> blr x1" }, { 0xd63f091f, 0xd63f0100, "blraaz x8 -> blr x8" },
	{ 0xd71f0a11, 0xd61f0200, "braa x16, x17 -> br x16" }, { 0xd61f0a1f, 0xd61f0200, "braaz x16 -> br x16" },
	{ 0xdac143e0, A64_NOP, "xpaci x0" }, { 0xdac147e3, A64_NOP, "xpacd x3" }, { 0xdac123e0, A64_NOP, "paciza x0" },
	{ 0xdac10100, A64_NOP, "pacia x0, x8" }, { 0xdac11a30, A64_NOP, "autda x16, x17" },
	{ 0x9ac23020, 0xca020020, "pacga x0, x1, x2 -> eor" },
	{ 0xf8200420, 0xf9400020, "ldraa x0, [x1] -> ldr" }, { 0xf8201420, 0xf9400420, "ldraa x0, [x1, #8] -> ldr" },
	{ 0xf87ff420, 0xf85f8020, "ldraa x0, [x1, #-8] -> ldur" }, { 0xf8201c20, 0xf8408c20, "ldraa x0, [x1, #8]! -> ldr !" },
	{ 0xf8600420, 0xf8600420, "ldraa x0, [x1, #-4096]: stays" },
	/* what is not one of them stays */
	{ 0xd65f03c0, 0xd65f03c0, "ret" }, { 0xd63f0020, 0xd63f0020, "blr" }, { 0xf8626820, 0xf8626820, "ldr x0, [x1, x2]" },
	{ 0xdac01000, 0xdac01000, "clz" }, { 0xdac00c00, 0xdac00c00, "rev" }, { 0x9ac22020, 0x9ac22020, "lsl" },
	{ 0xf8208020, 0xf8208020, "swp" }, { 0xd503237f, 0xd503237f, "pacibsp" }, { 0, 0, "zero" },
};

int
main(void)
{
	unsigned bad = 0;
	uint32_t page[8] = { 0xd2800000, 0xdac143e0, 0xd65f0fff, 0 };

	for (unsigned i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
		if (a64_identity(cases[i].is) != cases[i].to) {
			printf("FAIL %s: %#x\n", cases[i].what, a64_identity(cases[i].is));
			bad++;
		}
	}
	/* a page without PACIBSP is left alone; with it (or PACIASP) it is not */
	bad += a64_identity_page(page, 8) != 0 || page[1] != 0xdac143e0;
	page[7] = 0xd503233f;
	bad += a64_identity_page(page, 8) != 2 || page[1] != A64_NOP || page[2] != 0xd65f03c0;
	bad += a64_identity_page(page, 8) != 0;
	printf(bad ? "%u FAILED\n" : "a64_identity_test: all good\n", bad);
	return bad != 0;
}
