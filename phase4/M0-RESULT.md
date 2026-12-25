# M0 - verifikasi target (selesai, hanya baca; 2026-12-25)

## Hasil (observasi)
- iPhone 5s (GSM) = `iPhone6,1`, board `N51AP` (varian CDMA `iPhone6,2` = `N53AP`).
  Firmware terakhir: **iOS 12.5.8 (16H88)**, rilis 2026-01-26, status signed saat
  dicek lewat ipsw.me; ukuran IPSW 3.017.069.797 byte (~3,0 GB). iOS 12.5.7
  (16H81) sudah tidak signed tetapi URL CDN Apple masih ada.
- IPSW tidak diunduh penuh. Dengan `tools/remotezip.py` (repo induk, HTTP range
  request, CRC-32 diverifikasi) hanya diambil `BuildManifest.plist` (219.642 B)
  dan `kernelcache.release.iphone6` (13.334.432 B) ke
  `bahan/ipsw-iphone6-1-12.5.8/` (di-.gitignore).
  URL: https://updates.cdn-apple.com/2026WinterFCS/fullrestores/047-28551/FB7714DB-6E9C-4750-8012-082B09341569/iPhone_4.0_64bit_12.5.8_16H88_Restore.ipsw
- Kernelcache = IM4P `krnl`, builder `KernelCacheBuilder-1469.260.15`,
  kompresi `complzss`. Didekompres dengan `scripts/kc_decompress.py`
  (ukuran 26.665.520 B dan Adler-32 0xafb125ca cocok dengan header).
  Hasil: Mach-O 64-bit (`0xfeedfacf`, cputype `0x0100000c` = ARM64, MH_EXECUTE).
- Versi kernel di dalamnya: **xnu-4903.272.5** (dari string path sumber).
- Tag publik terdekat di apple-oss-distributions/xnu: **xnu-4903.270.47**
  (tersedia: 4903.221.2, .231.4, .241.1, .270.47). Selisih 4903.270.47 -> .272.5
  adalah revisi minor; tidak ada tag 4903.272.5 publik.
- sha256 (awal): BuildManifest ca4c199a..., kernelcache.release.iphone6 d0b4f1c3...

## Kesimpulan
- Target jalur B terverifikasi: userland iPhone 5s iOS 12.5.8 berjalan dengan
  kernel seri **xnu-4903**, dan sumber publik xnu-4903.270.47 hampir sama
  (selisih minor). Kernelcache asli bisa dipakai sebagai referensi simbol/ABI.
- Perlu diingat: kernelcache asli untuk A7 tidak bisa langsung dijalankan di
  Cortex-A53 (instruksi/register Apple-spesifik, kext Apple); tujuannya referensi.

## Belum dilakukan
- Mengunduh dmg root (system) iOS 12.5.8 (~2,9 GB) dan device tree `n51ap`:
  hanya saat diperlukan (M3/M6), dengan izin user.
