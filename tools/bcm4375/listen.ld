/* The places of the BCM4375B1's program 18.41.117 that listen.c calls (those below 0x150000 are in its ROM), and its own. */
pass = 0x23a9be | 1;
allowed = 0x2020e8 | 1;
okc_attach = 0x279070 | 1;
packet_get = 0x186e58 | 1;
packet_free = 0x186ec8 | 1;
copy = 0x1845fc | 1;
send_control = 0x1d9e70 | 1;
received_end = 0x239b02 | 1;
zeroed = 0x61304 | 1;
trim = 0x143ac0 | 1;
clock64 = 0x7861c | 1;
noise = 0x5b928 | 1;
channel = 0xa068 | 1;
other = 0xffba4 | 1;
set_hearing = 0x79eb0 | 1;
request = 0xc4160 | 1;
SECTIONS {
	. = 0x204218;
	.text : { *(.text.a_top) *(.text*) *(.rodata*) }
	/DISCARD/ : { *(.ARM*) *(.comment) *(.note*) }
}
