// "Kernel" palsu uji (EL1). Dimuat di 0x44004000, x0 = PA boot_args. Hanya memeriksa kontrak boot loader.
	.section .text.startup, "ax"
	.global _start
_start:
	msr	daifset, #0xf
	mov	x19, x0
	ldr	x1, =0x45000000
	mov	sp, x1
	mov	x0, x19
	bl	fk_main
1:	wfi
	b	1b
	.ltorg
