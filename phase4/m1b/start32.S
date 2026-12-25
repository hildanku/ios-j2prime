// A32 entry (dimuat LK di 0x40004000). Argumen LK r0,r1,r2 diteruskan ke shim_main.
	.syntax unified
	.arm
	.section .text.start
	.global _start
_start:
	nop				@ 0x00
	b	1f			@ 0x04
	.org	0x24
	.word	0x016f2818		@ magic zImage (jaga-jaga)
	.word	0
	.word	0x4000
1:	cpsid	aif
	ldr	sp, =0x40007f00		@ tumpukan di padding blob
	bl	shim_main
2:	wfi
	b	2b
	.ltorg
