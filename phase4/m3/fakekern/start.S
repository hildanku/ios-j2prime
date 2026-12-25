// "Kernel" palsu uji (EL1). Dimuat di 0x44004000, x0 = PA boot_args. Hanya memeriksa kontrak boot loader.
	.section .text.startup, "ax"
	.global _start
_start:
	msr	daifset, #0xf
	mov	x19, x0
	ldr	x1, =0x45000000
	mov	sp, x1
	adr	x1, vectors
	msr	vbar_el1, x1
	isb
	mov	x0, x19
	bl	fk_main
1:	wfi
	b	1b
	.ltorg

	.macro vec n
	.balign 128
	mov	x0, #\n
	b	exc_c
	.endm
	.text
	.balign 2048
vectors:
	vec 0
	vec 1
	vec 2
	vec 3
	vec 4
	vec 5
	vec 6
	vec 7
	vec 8
	vec 9
	vec 10
	vec 11
	vec 12
	vec 13
	vec 14
	vec 15
