// A64 entry di 0x40008000 setelah SMC berhasil.
	.text
	.global _start
_start:
	msr	daifset, #0xf
	ldr	x0, =0x40020000
	mov	sp, x0
	bl	hello_main
1:	wfi
	b	1b
	.ltorg
