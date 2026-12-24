#!/usr/bin/env python3
"""listen.c, built, as drivers/board/bcm4375_listen.h: what board/bcm4375.c writes over the chip's program, and what has to be
there before (another program than 18.41.117 is left as it is).

    clang --target=armv7r-none-eabi -mthumb -mcpu=cortex-r7 -mfloat-abi=soft -Os -ffreestanding -fno-builtin \\
        -fomit-frame-pointer -fno-unwind-tables -c listen.c -o listen.o
    ld.lld -T listen.ld --entry=top listen.o -o listen.elf
    llvm-objcopy -O binary listen.elf listen.bin; llvm-nm listen.elf > listen.nm
    python3 mkpatch.py listen.bin listen.nm > ../../drivers/board/bcm4375_listen.h
"""
import struct
import sys

PLACE, ROOM = 0x204218, 868


def bl(at, to):
    """Thumb-2's BL at `at` to `to`, as the four bytes in memory."""
    off = to - (at + 4)
    assert -(1 << 24) <= off < 1 << 24 and off % 2 == 0
    s = off >> 24 & 1
    j1, j2 = (off >> 23 & 1) ^ 1 ^ s, (off >> 22 & 1) ^ 1 ^ s
    return struct.pack('<HH', 0xf000 | s << 10 | off >> 12 & 0x3ff, 0xd000 | j1 << 13 | j2 << 11 | off >> 1 & 0x7ff)


def main():
    code = open(sys.argv[1], 'rb').read()
    names = {l.split()[2]: int(l.split()[0], 16) & ~1 for l in open(sys.argv[2])}
    assert len(code) <= ROOM and names['top'] == PLACE
    code += bytes(-len(code) % 4)
    print('/* Made by tools/bcm4375/mkpatch.py of listen.c; not to be edited. */')
    print('static const struct { uint32_t at, was, is; } listen_hooks[] = {')
    for at, was, now in (
            (0x23998e, bl(0x23998e, names['pass']), bl(0x23998e, names['received'])),
            (0x26cc7e, bl(0x26cc7e, names['okc_attach']), bl(0x26cc7e, names['attach'])),
            (0x1819a0, struct.pack('<I', names['allowed'] | 1), struct.pack('<I', names['asked'] | 1))):
        print('\t{ %#x, 0x%08x, 0x%08x },' % (at, *struct.unpack('<I', was), *struct.unpack('<I', now)))
    print('};\n#define LISTEN_AT %#xu\nstatic const uint32_t listen_code[] = {' % PLACE)
    words = struct.unpack('<%dI' % (len(code) // 4), code)
    for i in range(0, len(words), 8):
        print('\t' + ' '.join('0x%08x,' % w for w in words[i:i + 8]))
    print('};')


if __name__ == '__main__':
    main()
