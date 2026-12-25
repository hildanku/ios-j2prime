# Fase 4 - rencana bring-up jalur B (arm64: xnu-4903 + userland iPhone 5s)

Keputusan user (2026-12-25): **jalur B**. Status: rencana; belum ada kode.
Label: **[observasi]** sudah dicek, **[dugaan]** belum terbukti.

## Target
- Kernel: `xnu-4903.270.47` (arm + arm64 publik, apple-oss-distributions/xnu).
- Userland: iPhone 5s (A7, 1 GB RAM) iOS 12.5.x. **[dugaan]** build iOS 12.5.7
  memakai kernel dari seri xnu-4903; harus diverifikasi dengan membaca string
  versi kernelcache dari IPSW (jangan unduh seluruh IPSW: pakai
  `../tools/remotezip.py` milik repo induk untuk mengambil `kernelcache` dan
  `BuildManifest` saja; IPSW resmi dari CDN Apple via ipsw.me, izin user dulu).
- Perangkat: SM-G532G, MT6737T, 4x Cortex-A53 (ARMv8.0), RAM 0x40000000-0x9f5bffff
  (~1,37 GiB), layar 540x960, eMMC QN16BB 7,28 GiB.

## Yang sudah ada (observasi)
- Jalur boot 64-bit: boot shim SMC 0x82000200 (belum diuji; `phase3/AARCH64.md`).
- Umpan balik: framebuffer 0x7f900000 (7 MiB), ramoops 0x43f10000 (terbukti
  bertahan melewati reset, dibaca dari TWRP di `/sys/fs/pstore`).
- Shell root + backup partisi + `boot.img`/`recovery.img` stok untuk pulang.
- Device tree Linux hidup (`phase2/from-twrp/device-tree`) sebagai sumber alamat.
- Dari repo induk `ios-sweet` (Redmi Note 10 Pro, xnu-8796 + iOS 16.7), alat yang
  bisa dipakai ulang atau dijadikan contoh: `tools/mkadt.py` (ADT untuk XNU),
  `tools/mkpayload.py`, `tools/unpack_bootv2.py`, `tools/remotezip.py`,
  `tools/xnu-cc.py`, `tools/qemu-sweet.py`, `shim/` (loader dengan konsol
  framebuffer, FDT, font), `tools/mkiosroot.sh`, 84 patch di `xnu/patches/`
  (terhadap xnu-8796; tidak otomatis berlaku untuk xnu-4903).

## Tonggak (urut; satu per satu, tiap langkah menulis `boot` perlu izin user)
M0. Verifikasi target: string versi kernelcache iPhone 5s iOS 12.5.x vs tag
    xnu yang ada; catat nama build dan ukuran IPSW. (hanya baca)
M1. **Hello AArch64**: shim + program mini -> isi framebuffer berwarna + tulis
    teks ke ramoops, lalu reset. Membuktikan SMC dan alamat. Pulang: flash
    TWRP/boot stok via Download mode (Vol Up untuk konfirmasi layar peringatan).
M2. Konsol framebuffer teks (pakai kode `shim/console.c` + font repo induk) dan
    log ke ramoops sebagai fallback.
M3. Loader tahap-2: baca eMMC (MSDC0 di MT6735, perlu driver sendiri) dari
    partisi cadangan, muat kernel + ADT + ramdisk ke RAM, lompat. Lokasi image
    (mis. `userdata`/`cache`/`hidden`) = keputusan user nanti; jangan hapus
    Android tanpa persetujuan.
M4. ADT untuk MT6737T (`mkadt.py`): memori, GIC (0x10220000), timer,
    UART0 0x11002000, boot-args. Kernel XNU arm64 mencetak ke konsol (printf awal).
M5. Patch xnu-4903 untuk Cortex-A53 generik (bukan Cyclone/A7): sistem
    register Apple-spesifik, kebijakan CPU, PSCI v0.1 (SMP), timer, interrupt.
M6. Root HFS+ dari IPSW di eMMC, launchd jalan; lalu layar S6D78A0X02,
    sentuh, tombol, USB; render CPU (tanpa GPU).

## Risiko
- Banyak driver MediaTek dari nol (MSDC, GPIO/pinctrl, PMIC MT6323?, DSI panel).
- RAM ~1,37 GiB; iOS 12 di iPhone 5s (1 GB) jalan, tapi tanpa kompresi memori
  dan GPU kita lebih boros. **[dugaan]**
- Mengganti `boot` menggantikan TWRP; tiap siklus uji butuh Download mode (Vol Up
  lemah tapi masih berfungsi). Pertimbangkan menaruh TWRP di `recovery` dan
  image uji di `boot` bila ada cara masuk recovery tanpa tombol (belum ada).
- Samsung LK memuat kernel sebagai zImage; image arm64 besar tidak muat di
  `boot` (16 MiB): butuh loader tahap-2.
- `warranty_bit` sudah 1 (efek flash kustom), tidak bisa dibatalkan.

## Langkah berikutnya yang diusulkan
M0 (hanya baca) -> M1 (hello AArch64, butuh izin menulis `boot`).
