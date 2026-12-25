# M4 - ADT (Apple Device Tree) untuk MT6737T / xnu-4903 (2026-12-25)

Generator: `scripts/mkadt_j2.py OUT.adt [--dump] [--product N51AP.adt]`; pemeriksa: `scripts/check_adt_j2.py`.
Keluaran uji: `phase4/m4/out/j2.adt` (5368 B, gitignored). Memakai `tools/adt.py` repo induk.
Sumber analisis: xnu-4903.270.47 publik (dibaca via `gh api`, tidak diunduh ke repo).

## Yang DIBACA xnu-4903 di jalur boot awal (observasi dari source)
| Pembaca | Kebutuhan ADT |
| --- | --- |
| `pe_identify_machine.c` (clock) | `/cpus/*`: `state=="running"` (hanya cpu itu dihitung), `timebase-frequency`, `bus/memory/peripheral/fixed/clock-frequency` (default 24 MHz bila tak ada) |
| `ml_parse_cpu_topology` | `/cpus/*`: `cpu-id`, `state` (tepat 1 "running" = boot cpu, kalau tidak panic), `reg` (u32 = phys id); jumlah dibatasi boot-arg `cpus=` |
| `pe_arm_get_soc_base_phys` | `arm-io`: `device_type` -> `gPESoCDeviceType`, `ranges[1]` (u64 kedua) = basis fisik SoC (!=0) |
| `pe_arm_map_interrupt_controller` | node `interrupt-controller="master"`: `reg` = {offset, size} u64 relatif basis SoC; node `device_type="timer"`: `reg` |
| `pe_init.c` | `/chosen` (`debug-enabled`, `firmware-version`, `unique-chip-id`, `dram-vendor-id`), `/chosen/memory-map` (BootCLUT, Pict-FailedBoot), `/chosen/iBoot` (opsional), device-tree `target-type`, `model` |
| lain-lain | `/defaults` (`pmap-max-asids` opsional), `pram` (opsional), `mcc`/cpu-debug-interface (opsional) |

`boot_args` (pexpert/arm64/boot.h, **revisi 2 / versi 2**) yang dilewatkan loader di `x0`:
`u16 Revision, u16 Version, u64 virtBase, u64 physBase, u64 memSize, u64 topOfKernelData, Boot_Video{base,display,
rowBytes,width,height,depth (6x u64)}, u32 machineType, void *deviceTreeP, u32 deviceTreeLength, char CommandLine[256],
u64 bootFlags, u64 memSizeActual`. Loader (belum ditulis) mengisinya: physBase/memSize, video = FB (0x7fafe000, 2160 B
per baris, 540x960, depth 32), deviceTreeP = alamat ADT di RAM, CommandLine mis. `-v serial=3 debug=0x14e cpus=1`.

## Keputusan di ADT ini
- **RAM XNU** = `0x44000000` + `0x34000000` (832 MiB) [OBS: /proc/iomem bebas 43030000-77ffffff; ramoops 43f10000..
  43feffff dan ATF 43000000-4302ffff berada di bawah 0x44000000; loader kita di 0x40004000]. Sisanya (0x80000000-
  0x9f5bffff, 502 MiB) belum dipakai (terpisah oleh 0x78000000-0x7fffffff: consys/framebuffer/reserved).
- **CPU**: 4x Cortex-A53, `reg` = Aff0 0..3 [OBS DT Linux], 1,3 GHz, timebase 13 MHz (CNTFRQ). Hanya cpu0 "running".
- **arm-io** `device_type=mt6737t-io`, `ranges = {0, 0x10000000, 0x10000000}`; anak: `gic` (0x10220000, "master"),
  `timer` (APXGPT 0x10004000 + `cpuxgpt` 0x10200000), `uart0` (0x11002000), `msdc0` (0x11230000), `wdt` (0x10212000).
- **Identitas**: `compatible N51AP,iPhone6,1`, `model iPhone6,1`, `target-type N51`, `chip-id 0x8960` [GUESS A7].
  `unique-chip-id` sintetis. `/product` BELUM ADA: harus dari DeviceTree N51AP asli (lihat di bawah).

## DeviceTree N51AP asli (diunduh 2026-12-25, izin user) [observasi]
- `Firmware/all_flash/DeviceTree.n51ap.im4p` (103.685 B, CRC-32 ok) dari IPSW 12.5.8, di
  `bahan/ipsw-iphone6-1-12.5.8/devicetree/` (gitignored). TIDAK terenkripsi (IM4P polos, `tools/adt.py unwrap`
  -> `n51ap.adt` 103.624 B). Root: `device_type=bootrom`, `compatible N51AP|iPhone6,1|AppleARM`,
  `crypto-hash-method=sha1`; arm-io: `device_type=s5l8960x-io`, `compatible arm-io,s5l8960x`, `ranges={0,0x200000000,
  0x100000000}` (SoC base asli 0x2_0000_0000), 55 anak (aic, aic-timebase, pmgr, wdt, gpio, mcc, uart0-6, disp0...);
  cpus `compatible apple,cyclone`, `state running/waiting`, properti frekuensi 8 B. Nilai iBoot (chip-id, board-id,
  display-scale, serial, dsb.) berupa placeholder/nol di file; `/product` penuh dengan anak (camera, facetime...),
  `artwork-scale-factor=2`, `product-name=iPhone 5s`.
- `mkadt_j2.py --product` menyalin `/product` lengkap (rekursif, tanpa properti placeholder, phandle di-nomori ulang,
  tanpa duplikat) + `buttons`; ADT hasil 9392 B, `check_adt_j2.py` semua OK.

## Belum diketahui / harus dikerjakan
1. (SELESAI) /product dari N51AP asli sudah dipakai. Masih tebakan: `chip-id` 0x8960 (konsisten s5l8960x), `bus/memory-frequency`.
2. **Interrupt controller**: xnu-4903 untuk A7 memakai AIC, bukan GIC: `pe_arm_map_interrupt_controller` hanya
   memetakan `reg`; driver interrupt (AIC) dan timer (Apple "pe_arm_init_timer" memakai arch timer + FIQ) harus
   diganti/ditambal di M5 (GICv2 0x10220000 + arch timer yang CNTPCT-nya beku: perlu CPUXGPT dinyalakan).
3. `bus/memory-frequency`, `display-scale`, `chip-id` masih tebakan; nilai asli dari N51AP tree.
4. IOKit mencocokkan driver lewat `compatible`/`device_type` di ADT; node `/arm-io/*` harus disesuaikan dengan kext
   (IOKit) yang tersisa; sebagian besar kext Apple untuk A7 tidak akan cocok (M5/M6).
