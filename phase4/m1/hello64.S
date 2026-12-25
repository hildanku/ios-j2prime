// M1 program AArch64 (berjalan setelah SMC dari shim32.S) di 0x40008000.
// MMU mati: semua akses data harus sejajar (aligned). Isi framebuffer
// 0x7f900000 dengan 4 pita 240 baris (asumsi 540 px x 4 byte/piksel):
//   1: dword 0x00ff0000   2: 0x0000ff00   3: 0x000000ff   4: 0x00ffffff
// Urutan kanal (BGRA/RGBA) terbaca dari warna pita 1 dan 3 (merah<->biru).
	.text
	.global _start
_start:
	msr	daifset, #0xf
	ldr	x0, =0x7f900000
	ldr	x2, =0x00ff000000ff0000
	bl	band
	ldr	x2, =0x0000ff000000ff00
	bl	band
	ldr	x2, =0x000000ff000000ff
	bl	band
	ldr	x2, =0x00ffffff00ffffff
	bl	band
	dsb	sy
1:	wfi
	b	1b

band:	ldr	x1, =64800		// 240*540*4/8 dword
2:	str	x2, [x0], #8
	subs	x1, x1, #1
	b.ne	2b
	ret
	.ltorg
