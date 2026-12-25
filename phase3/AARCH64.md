# Fase 3 - boot AArch64 di MT6737T (riset, 2026-12-25)

Kesimpulan singkat: **kernel AArch64 kemungkinan besar bisa dijalankan** lewat
"boot shim" yang memanggil SMC ke ATF; HP ini disebut eksplisit di proyek
shim itu. Belum diuji di HP ini. Butir berlabel **[dugaan]** belum terbukti.

## Observasi
- Sumber: `twinlunarstarz-dev/bootshim-mt6735` (mirror dari
  `gitlab.com/mt6735-mainline/bootshim`, lisensi MIT, 5 berkas, `main.S` 625 B),
  dibaca lewat `gh api` (tidak diunduh).
- README: bootloader beberapa perangkat MT6735 tidak punya mekanisme beralih ke
  AArch64; ATF (secure monitor) MT6735 punya kodenya. Daftar perangkat yang
  diketahui bermasalah: **Samsung Galaxy Grand Prime+ (MT6737T)** = HP ini.
- Cara kerja shim (`main.S`): `r0 = 0x82000200` (MTK_SIP_KERNEL_BOOT_AARCH32),
  `r1 = alamat mulai AArch64`, lalu `smc #0`. ATF mengalihkan CPU boot ke
  AArch64 di alamat itu.
- Tata letak payload (SConstruct): shim di `0x40004000` (aarch32_base), program
  AArch64 ditempel di `0x40008000` (aarch64_base).
- Cocok dengan HP ini: header `boot.img` stok punya `kernel_addr=0x40004000`,
  `ramdisk_addr=0x44000000`, `tags_addr=0x4e000000`, page 2048;
  `/proc/iomem` menunjukkan kernel Linux di `0x40004000`.
- Bukti ATF ada di HP ini: area `atf-reserved-memory` `0x43000000-0x4302ffff`
  dan `0x9f5c0000-0x9fffffff`; psci v0.1 dari device tree; mpidr 0x80000000-3.
- LK stok memuat zImage/kernel mentah ke `0x40004000` dan melompat dalam
  mode 32-bit; String LK tidak menunjukkan jalur `lk_jump64`/bootopt, konsisten
  dengan klaim README (bootloader "rusak" untuk 64-bit).
- CPU: 4x Cortex-A53, mpidr 0x80000000..3, `Features` termasuk aes/sha/crc32.
- Framebuffer yang ditinggalkan LK: `fb_base=0x7f900000`, `vram=7340032`
  (7 MiB), panel `s6d78a0x02` DSI 540x960. Bisa dipakai sebagai output visual
  tanpa UART.
- Log tanpa UART: ramoops di `0x43f10000` terbukti bertahan melewati reset
  (lihat `phase2/FINDINGS.md`).

## Batasan (dari README)
- Bootloader mengharapkan zImage; image arm64 mentah besar mungkin tidak muat di
  partisi `boot` (16 MiB; `boot.img` stok 9,9 MB). Alternatif: muat loader
  sekunder dari storage lain. Kernel XNU arm64 + root biasanya jauh lebih
  besar, jadi stage-2 loader hampir pasti perlu.

## Belum diketahui / harus diuji
1. **[dugaan]** SMC 0x82000200 berfungsi di ATF HP ini (butuh tes langsung).
2. Cara memuat kernel/ramdisk besar (eMMC `userdata`/partisi bebas via loader
   AArch64 sendiri yang membaca MSDC0 eMMC).
3. Cara mendapat umpan balik: framebuffer 0x7f900000 dan ramoops 0x43f10000.
4. Siklus uji: image uji di `boot` menggantikan TWRP, sehingga kembali ke TWRP
   butuh Download mode (Vol Up untuk konfirmasi) + flash ulang TWRP ke `boot`.

## Rencana tes pertama (belum dijalankan, butuh persetujuan karena menulis `boot`)
Program AArch64 mini: tulis pola/teks ke ramoops `0x43f10000` dan isi
framebuffer `0x7f900000` dengan warna, lalu `wfi`/reset. Bungkus dengan shim,
jadikan `boot.img` (dengan header stok), flash ke `boot` dengan Heimdall.
Jalan pulang: `bahan/stock-boot-recovery/boot.img` atau TWRP lewat Download mode.
