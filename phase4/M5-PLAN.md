# M5 - xnu-4903 untuk MT6737T (Cortex-A53): rencana (2026-12-25)

Source: `kernel-src/xnu-4903.270.47/` (tarball tag publik apple-oss-distributions/xnu, 11.927.182 B,
sha256 099c1c50c4cef4db5fcf4df6a6314498693ad52ed5e813201e2cf442e22985fe; diunduh atas izin user; gitignored).

## Temuan kunci [observasi dari source]
xnu-4903 SUDAH mendukung satu SoC Cortex-A53 non-Apple: **BCM2837 (Raspberry Pi 3)**
(`SUPPORTED_ARM64_MACHINE_CONFIGS = S5L8960X T7000 T7001 S8000 S8001 T8010 T8011 BCM2837`, `config/MASTER.arm64.bcm2837`).
Itu cetakan untuk MT6737T. Titik sentuh BCM2837 (hanya ~10 tempat):
| Berkas | Isi |
| --- | --- |
| `makedefs/MakeInc.def` | `MACHINE_FLAGS_ARM64_BCM2837 = -DARM64_BOARD_CONFIG_BCM2837` + daftar machine config |
| `pexpert/pexpert/arm64/board_config.h:167` | `BCM2837`, `ARM_ARCH_TIMER`, `__ARM_L2CACHE_SIZE_LOG__`, `ARM_BOARD_CLASS_BCM2837`, `CPU_COUNT 4` |
| `pexpert/pexpert/arm64/BCM2837.h` | `NO_MONITOR`, `NO_ECORE`, alamat GPIO/AUX UART, `PLATFORM_PANIC_LOG_PADDR/SIZE` |
| `osfmk/arm/proc_reg.h:187,331,541` | konstanta arsitektur (`__ARM_VMSA__ 8`, cache line/size/way) |
| `osfmk/arm64/start.s:675` | routing interupsi timer ke FIQ lewat register SoC (BCM local 0x40000040+4*cpu) sebelum MMU |
| `osfmk/arm64/machine_routines.c:1848` | `fiq_context_bootstrap` (WFE timeout/event stream) |
| `pexpert/arm/pe_identify_machine.c:99,324,686` | clock tetap untuk `bcm2837-io`; `tbd_ops` kosong |
| `pexpert/arm/pe_serial.c:701-845` | UART mini (AUX) polling untuk konsol serial |
Jadi M5 = tambah `MT6737T` dengan pola yang sama, bukan menulis dari nol.

## Pekerjaan nyata yang tersisa (urut)
1. **Build.** Toolchain xnu (migcom, ctfconvert, Apple clang, SDK Kernel.framework) tak ada di Linux. Repo induk
   membangun xnu-8796 di GitHub Actions macos-14 (blacktop/darwin-xnu-build), yang TIDAK mendukung tag 4903. Perlu
   workflow baru yang membangun tag ini dengan `ARCH_CONFIGS=ARM64 MACHINE_CONFIGS=MT6737T KERNEL_CONFIGS=DEVELOPMENT`.
   Risiko: source 2018 vs Xcode modern (patch kompilasi). Butuh repo GitHub (push dengan izin user).
2. **Board config MT6737T**: `MASTER.arm64.mt6737t` (salin BCM2837), `MakeInc.def`, `board_config.h`, `MT6737T.h`
   (alamat UART0 0x11002000, ramoops/panic log, `NO_MONITOR NO_ECORE CPU_COUNT 4`), `pe_identify_machine.c`
   (`mt6737t-io`, kecocokan dengan `device_type` di ADT kita).
3. **Timer + interupsi (inti risiko).** XNU arm64 mengirim tick lewat FIQ dari virtual timer (CNTV). BCM2837 memetakannya
   ke FIQ lewat register lokal SoC. Di MT6737T timer arch adalah PPI GICv2 (ID 27 virtual, 30 phys) yang dikirim sebagai
   IRQ NS, dan FIQ-routing butuh SCR_EL3 (ATF, tidak bisa diubah). Pilihan: (a) tambal handler IRQ XNU agar membaca
   GICC_IAR (0x10222000) dan memperlakukan PPI timer sebagai tick; (b) loader di EL2 menjalankan hypervisor tipis yang
   menyuntikkan FIQ virtual (HCR_EL2.FMO/VF). (a) lebih sederhana. Plus `CNTPCT` beku: nyalakan CPUXGPT (0x10200000)
   dulu, atau pakai GPT4 (0x10004040+8, terbukti berjalan) sebagai sumber `mach_absolute_time`.
4. **Konsol**: pakai ramoops (0x43f10000, terbukti) lewat `PE_kputc` + framebuffer; UART MT6577 (0x11002000) tidak
   terjangkau (MUIC rustproof). `cpus=1`, `-v`, `serial=0`.
5. **Loader**: muat Mach-O kernel hasil build (segmen sesuai LC_SEGMENT_64, bukan blob datar), hitung `virtBase`/
   `physBase`/`topOfKernelData`, entry dari LC_UNIXTHREAD. Kernelcache iOS asli tidak dipakai; kernel yang kita bangun.
6. **Uji dahulu di QEMU** (`virt`, cortex-a53, GICv2) memakai `tools/qemu-sweet.py` sebagai referensi; HP untuk konfirmasi.

## Keputusan yang jadi hak user
- Push repo ini ke GitHub PRIVATE (`svega-labs/ios-j2prime`, 16+ commit belum di-push) untuk memakai Actions macOS.
