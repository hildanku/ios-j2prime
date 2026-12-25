# M1b - HASIL: AArch64 berjalan di SM-G532G (2026-12-25)

## Log dari /sys/fs/pstore/console-ramoops dan /proc/last_kmsg (observasi)
```
J2P-M1B
shim A32 ran
lk r0=00000000
lk r1=00001a4f
lk r2=48000000
A64 ran
CurrentEL=00000008
MPIDR=80000000
SCTLR_EL1=30c00820
bands drawn, resetting
```
`last_kmsg` header: `hw_status: 1` (reset watchdog). HP kembali ke TWRP sendiri
~53 detik setelah `adb reboot` dari TWRP.

## Yang terbukti
- Bootloader Samsung/MediaTek menerima image dengan kernel non-zImage dan
  menjalankannya (shim A32 jalan, magic zImage di 0x24 disertakan).
- **SMC 0x82000200 ke ATF berfungsi**: CPU boot pindah ke AArch64 di
  0x40008000. Program A64 berjalan.
- **Level pengecualian: EL2** (`CurrentEL` = 0x8 = EL2 << 2). Cpu boot =
  MPIDR 0x80000000 (core 0). `SCTLR_EL1` = 0x30c00820 = nilai reset (MMU/cache
  mati). Untuk XNU (jalan di EL1) kita harus turun dengan `eret`/set HCR_EL2.
- Argumen LK ke shim: r0=0, r1=0x1a4f (machine type MT6735), r2=0x48000000
  (pointer DT/ATAGS hasil LK).
- DRAM bertahan melewati reset watchdog bila `DDR_RESERVE` di MODE disetel
  (kita set sendiri; kernel Linux tidak perlu pernah jalan).
- Zona log **0x43fce000** = `console-ramoops` (cprz) terkonfirmasi; format
  header 12 B sesuai.
- Alur "reset warm lalu chainload TWRP" bekerja; loop uji: dari TWRP
  `adb reboot` -> image uji jalan -> reset -> TWRP, tanpa Download mode.

## Kegagalan sebelumnya (dijelaskan)
Percobaan pertama M1b: pstore kosong karena user mencabut baterai sebelum
membaca; baterai dicabut = DRAM kehilangan daya = log hilang. Percobaan kedua
(tanpa cabut baterai/USB, hanya `adb reboot`) berhasil.

## Belum diketahui
- Apakah pita warna terlihat di layar (framebuffer 0x7f900000, 540x960): belum
  dilaporkan user. Log menyatakan "bands drawn".
- Urutan kanal piksel (BGRA/RGBA) dan lebar baris sebenarnya.

## Implikasi untuk Fase 4
M1 tercapai. Berikutnya: M2 konsol teks di framebuffer, M3 loader tahap-2 +
driver eMMC (MSDC0), lalu turun ke EL1 dan memanggil XNU arm64.
Catatan loop pengembangan: menulis `boot` dari TWRP (`dd`) menghindari
Download mode, tapi itu operasi tulis dan tetap perlu izin per langkah.
