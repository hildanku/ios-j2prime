# Fase 3 - riset target iOS (hanya baca; 2026-12-25)

Semua butir **observasi** dari GitHub/web kecuali ditandai **[dugaan]**.

## Sumber XNU publik yang punya ARM (repo apple-oss-distributions/xnu)
Dicek lewat `gh api` pada tag terakhir tiap seri:
| Tag | `osfmk/arm` (32-bit) | `osfmk/arm64` | Catatan |
| --- | --- | --- | --- |
| xnu-3247 / xnu-3248.60.10 (iOS 9 era) | tidak ada | tidak ada | tanpa ARM |
| xnu-3789.70.16 (iOS 10 era) | tidak ada | tidak ada | tanpa ARM |
| **xnu-4570.71.2** (iOS 11 era) | **ada, 92 berkas** | ada (48) | config `MASTER.arm` + `MASTER.arm64` |
| **xnu-4903.270.47** (iOS 12 era) | ada (92) | ada (50) | + `MASTER.arm64.bcm2837` (Raspberry Pi 3!) |
- `xnu-4570/osfmk/arm` berisi kode 32-bit lengkap: `pmap.c` (282 KB),
  `locore.s`, `start.s`, `trap.c`, `cpu.c`, `arm_init.c`, `machine_routines*`.
  `pexpert/arm` ada (pe_init, pe_serial, pe_kprintf, ...).
- Jadi **sumber kernel publik untuk iOS 9/10 tidak punya ARM sama sekali**;
  ARM 32-bit baru tersedia di xnu-4570.

## Implikasi
Jalur A - 32-bit (armv7): kernel xnu-4570 + userland armv7.
- Perangkat armv7 terakhir: iPhone 5 -> iOS 10.3.4, iPhone 4s -> iOS 9.3.6
  (IPSW iPhone5 10.3.4 ~1,9 GiB; ipsw.me; status signing berubah-ubah).
- **[dugaan]** Kernel iOS 11-era dengan userland iOS 10: selisih satu versi
  mayor; kemungkinan banyak mismatch (syscall, Mach/XPC, kext). iOS 11 tidak
  punya userland 32-bit untuk iPhone; watchOS 4 armv7k ABI berbeda.
Jalur B - 64-bit (arm64): kernel xnu-4903 + userland iPhone 5s (A7) iOS 12.5.x.
- **[dugaan]** iPhone 5s hanya 1 GB RAM dan menjalankan iOS 12, jadi RAM 1,37 GiB
  HP ini cukup. Kernel xnu-4903 cocok dengan seri iOS 12.
- Hambatan (UPDATE: lihat `phase3/AARCH64.md`, ada jalan lewat boot shim): apakah LK/ATF HP ini bisa memulai kernel AArch64? Android di sini
  32-bit (`armv7l`); `boot.img` stok: kernel_addr 0x40004000, ramdisk 0x44000000,
  tags 0x40f00000, page 2048. String `lk.bin` tidak menunjukkan dukungan boot
  64-bit (tidak ada "64bit"/"aarch64"/jump-SMC). Absennya string hanya petunjuk,
  bukan bukti.
Kedua jalur: CPU Cortex-A53 mendukung AArch32 dan AArch64; boot awal di HP ini
terbukti 32-bit.

## Belum diketahui / perlu diuji
- Bisakah kernel AArch64 dijalankan (lewat LK, atau stub 32-bit + SMC ke ATF)?
- Seberapa jauh iOS 10.3.4 userland berjalan di atas xnu-4570 (jalur A)?
- Status signing IPSW (hanya relevan untuk unduh; file dari Apple CDN).
