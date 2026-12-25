// M1 boot shim (AArch32). Dimuat bootloader Samsung/MediaTek di 0x40004000
// sebagai "kernel", lalu minta ATF (SMC 0x82000200) memindahkan CPU boot ke
// AArch64 di 0x40008000. Ide dan nomor SMC: proyek bootshim-mt6735 (MIT),
// lihat phase3/AARCH64.md. Kode ini ditulis ulang, bukan disalin.
//
// Diagnostik visual (framebuffer 0x7f900000, 540x960, 4 byte/piksel):
//   garis magenta di atas  = shim berjalan
//   garis kuning di bawahnya = SMC KEMBALI (gagal); pita warna AArch64 menimpa
//   garis magenta bila SMC berhasil dan hello64 berjalan.
	.syntax unified
	.arm
	.section .text
	.global _start
_start:
	nop				@ 0x00 (kepala kernel stok: mov r0,r0)
	b	start			@ 0x04
	.org	0x24
	.word	0x016f2818		@ magic zImage (jaga-jaga bila LK memeriksa)
	.word	0			@ alamat awal zImage
	.word	shim_end - _start	@ alamat akhir zImage
start:
	cpsid	aif
	ldr	r4, =0x7f900000		@ framebuffer
	ldr	r5, =(96 * 540)		@ 96 baris
	ldr	r6, =0x00ff00ff		@ magenta
1:	str	r6, [r4], #4
	subs	r5, r5, #1
	bne	1b

	ldr	r0, =0x82000200		@ MTK_SIP_KERNEL_BOOT_AARCH32
	ldr	r1, =0x40008000		@ mulai AArch64 di sini
	smc	#0

	@ hanya tercapai bila SMC gagal. r4 tidak dijamin utuh setelah SMC:
	@ muat ulang penunjuk (lanjut tepat di bawah garis magenta).
	ldr	r4, =(0x7f900000 + 96 * 540 * 4)
	ldr	r5, =(96 * 540)
	ldr	r6, =0x00ffff00		@ kuning
2:	str	r6, [r4], #4
	subs	r5, r5, #1
	bne	2b
3:	wfi
	b	3b
	.ltorg
shim_end:
