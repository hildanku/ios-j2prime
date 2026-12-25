// Stub uji A64 di EL1 (dimuat loader ke 0x60000000). MMU mati. _start HARUS di awal .text.
	.section .text.startup, "ax"
	.global _start
_start:
	msr	daifset, #0xf
	ldr	x0, =0x60200000
	mov	sp, x0
	adr	x0, vectors
	msr	vbar_el1, x0
	isb
	bl	stub_main
1:	wfi
	b	1b

	.text
	.balign 16
common:
	sub	sp, sp, #160
	stp	x0, x1, [sp, #0]
	stp	x2, x3, [sp, #16]
	stp	x4, x5, [sp, #32]
	stp	x6, x7, [sp, #48]
	stp	x8, x9, [sp, #64]
	stp	x10, x11, [sp, #80]
	stp	x12, x13, [sp, #96]
	stp	x14, x15, [sp, #112]
	stp	x16, x17, [sp, #128]
	stp	x18, x30, [sp, #144]
	ldr	x0, [sp, #0]
	bl	exc_c
	ldp	x0, x1, [sp, #0]
	ldp	x2, x3, [sp, #16]
	ldp	x4, x5, [sp, #32]
	ldp	x6, x7, [sp, #48]
	ldp	x8, x9, [sp, #64]
	ldp	x10, x11, [sp, #80]
	ldp	x12, x13, [sp, #96]
	ldp	x14, x15, [sp, #112]
	ldp	x16, x17, [sp, #128]
	ldp	x18, x30, [sp, #144]
	add	sp, sp, #160
	eret

	.macro vec n
	.balign 128
	mov	x0, #\n
	b	common
	.endm
	.balign 2048
	.global vectors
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
	.ltorg
