# M1 - Hello AArch64 (dibangun, BELUM di-flash)

Bangun: `./scripts/build_m1.sh` (butuh clang + binutils-aarch64-linux-gnu +
binutils-arm-none-eabi). Hasil di `phase4/m1/out/` (di-.gitignore):
`boot_m1.img` (3.146.000 B). Build deterministik.

## Isi
- `shim32.S` (A32, 144 B) di 0x40004000: magic zImage di 0x24; garis magenta
  (96 baris) di framebuffer; `smc` 0x82000200 -> mulai AArch64 di 0x40008000;
  bila SMC kembali: garis kuning di bawah magenta lalu `wfi`.
- `hello64.S` (A64, 104 B) di 0x40008000 (offset 0x4000 dalam "kernel"): isi
  framebuffer 0x7f900000 dengan 4 pita (240 baris, dword 0x00ff0000, 0x0000ff00,
  0x000000ff, 0x00ffffff), lalu `wfi`.
- `scripts/mkboot_j2.py`: mengganti HANYA kernel di boot.img stok; ramdisk, DT
  DTBH, cmdline (`bootopt=64S3,32N2,32N2`), alamat, trailer 272 B stok utuh.
  Diverifikasi byte per byte terhadap stok (hanya kernel_size dan id berubah).

## Hasil yang diharapkan di layar (setelah menyalakan HP normal)
| Terlihat | Arti |
| --- | --- |
| Logo Samsung / boot loop / layar mati | LK menolak image atau framebuffer bukan di alamat itu |
| Garis magenta di atas saja | shim jalan, tapi SMC tidak kembali dan AArch64 tidak jalan / FB cocok sebagian |
| Magenta + kuning di bawahnya | shim jalan, **SMC kembali (gagal)** |
| 4 pita warna (garis magenta tertimpa) | **SMC berhasil, AArch64 jalan** |
Dari pita: hijau = kanal hijau OK; pita 1 merah & pita 3 biru = BGRA, terbalik = RGBA.

## Flash (menulis `boot`; menggantikan TWRP) - perlu izin
1. HP mati -> Download mode (Vol Down+Home+Power, Vol Up konfirmasi), colok USB.
2. `heimdall flash --boot phase4/m1/out/boot_m1.img --no-reboot`
3. Cabut USB, restart HP (tahan Vol Down+Power ~10 dtk atau lepas baterai), lalu
   nyalakan biasa (Power). Amati layar.

## Jalan pulang
Download mode lagi, lalu flash salah satu:
- TWRP: `heimdall flash --boot bahan/twrp/extracted/recovery.img --no-reboot`
- Boot stok: `heimdall flash --boot bahan/stock-boot-recovery/boot.img --no-reboot`
Download mode tidak bergantung pada `boot`, jadi selalu bisa dimasuki.

## Catatan risiko
- Tidak menyentuh preloader/LK/partisi lain; hanya `boot` (backup stok ada).
- Header+DT+ramdisk stok dipertahankan agar LK menerima image (TWRP dari
  partisi boot terbukti diterima).
