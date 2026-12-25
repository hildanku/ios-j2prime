# HANDOFF - iOS di Samsung SM-G532G (J2 Prime / Grand Prime Plus)

Diperbarui 2026-12-25 (akhir sesi 2). Bahasa kerja dengan user: **Indonesia**. Label: **[observasi]** = terukur/terbukti,
**[dugaan]** = belum terbukti. Baca juga `LOG.md` (kronologi lengkap), `PLAN.md`, `phase4/PLAN.md`, `phase4/M4-DESIGN.md`,
`phase4/M5-PLAN.md`, `phase2/FINDINGS.md`. Repo: `/home/svega/Documents/projects/code/ios-project-j2/ios-rnd-for-j2-prime`
(repo git sendiri, bersarang di repo induk `ios-project-j2`; remote `git@github.com:svega-labs/ios-j2prime.git`, PRIVATE,
sudah di-push sampai commit terbaru; branch `main`).

## 1. Tujuan dan keputusan
- Menjalankan iOS di SM-G532G: kernel **xnu-4903.270.47** (publik) yang kita port + userland iPhone 5s (iPhone6,1/N51AP)
  **iOS 12.5.8 (16H88)**. Keputusan user: jalur B (xnu-4903). Android boleh dihapus kelak (belum), tapi tiap tulis ke HP
  butuh izin eksplisit.
- Milestone: M0 verifikasi (selesai) -> M1 AArch64 hello (selesai) -> M2 konsol layar (selesai) -> **M3 loader tahap-2
  (selesai: eMMC, pack, EL2->EL1, Mach-O, CPUXGPT)** -> M4 ADT (selesai) -> **M5 port xnu (sedang: build selesai, boot
  belum)** -> M6 root HFS+/launchd/layar/sentuh.

## 2. ATURAN KERJA
- **Setiap tulis ke HP butuh izin eksplisit user** (pola: user bilang "Ya, tulis & reboot"/"eksekusi"). Sebelum menulis,
  sebutkan persis apa yang ditulis (partisi, berkas, sha256). Unduhan berkas juga butuh izin (nama, sumber, ukuran).
  Push ke GitHub dan menjalankan CI macOS juga atas izin user (sudah diberikan untuk repo ini; macOS runner = 10x menit).
- Privasi: serial HP, IMEI, `cordon=`/`connie=` di cmdline, dump mentah, artefak Apple (n51ap.adt, ADT hasil, IPSW) TIDAK
  boleh masuk git (`.gitignore`: backups/ bahan/ kernel-src/ phase2/from-twrp/ phase4/*/out/ *.adt *.img *.bin ...).
  Jangan tulis serial HP di LOG/commit/jawaban (output `adb devices -l` memuat serial: jangan ditempel).
- `notes.txt` di folder proyek BUKAN buatan Claude: jangan disentuh/di-commit.
- Commit akhiri dengan: `Co-Authored-By: Claude Sonnet 5.5 <noreply@anthropic.com>`. Jangan push tanpa diminta (push sekarang
  sudah disetujui untuk repo ini, tetap beri tahu). Gaya jawaban: ringkas, jujur, bedakan observasi vs dugaan.
- Shell = **zsh**: glob yang tak cocok = error. `adb shell` dengan `*` WAJIB diberi kutip tunggal:
  `adb shell 'readlink -f /dev/block/platform/*/*/by-name/boot'`. Jangan `pkill -f 'gh run watch'` (membunuh shell sendiri).
  `sleep` panjang diblokir: tunggu CI dengan `gh run watch ... ` di background (`run_in_background`).
- Selalu pakai path absolut/`cd` ke folder proyek (kesalahan lama: menulis ke `ios-project-j2/phase4`). **Folder salah
  `ios-project-j2/phase4` (hanya `m1b`) masih ada di repo induk; USER yang harus menghapus**:
  `rm -r /home/svega/Documents/projects/code/ios-project-j2/phase4`.

## 3. Perangkat [observasi]
- SoC MT6737T, 4x Cortex-A53, RAM 0x40000000-0x9f5bffff (terpecah), eMMC 7,28 GiB (MSDC0 0x11230000), layar 540x960,
  Android 6.0.1 32-bit, bootloader LK + ATF. Boot kita: LK memuat `boot` (16 MiB) -> shim A32 -> SMC 0x82000200 -> A64 di EL2.
- Partisi: boot=p14, recovery=p17 (TWRP juga), **cache=p27 (400 MiB, kini dipakai mentah untuk pack kita; ext4-nya sengaja
  tertimpa, backup di `backups/cache/cache_p27_20261225.raw.gz`)**, userdata=p29, system=p26. Backup partisi penting ada di
  `backups/20261225/` dan `backups/salinan-2/` (berisi IMEI: jangan dibagikan). Firmware stok & TWRP di `bahan/`.
- RAM bebas untuk kita: 0x43030000-0x77ffffff (ATF 0x43000000-4302ffff, ramoops 0x43f10000-0x43feffff, MTK ram_console
  0x43f00000). XNU: physBase 0x44000000, 832 MiB (0x34000000). FB scanout 0x7fafe000 (pitch 2160, ARGB8888).
- Log tanpa UART: zona console ramoops 0x43fce000 (0x10000, header 'DBGC',start,size). DRAM bertahan melewati WDT reset;
  **cabut baterai = log hilang**. Dibaca dari TWRP: `adb exec-out 'cat /proc/last_kmsg'`.
- WDT TOPRGU 0x10212000, maks ~30 dtk, tanpa kick = reset warm (DDR dipertahankan). Image uji memakai 28 dtk.
- **Counter arch timer beku sampai CPUXGPT dinyalakan** lewat SMC ATF (lihat 5). GPT4 (0x10004040+8) selalu berjalan.
- Charger mode: nyalakan dengan **tahan Power dulu sampai logo Samsung, baru colok USB**. Pemulihan keras: Download mode
  (Vol Down+Home+Power, lalu Vol Up) + `heimdall flash --boot bahan/twrp/extracted/recovery.img --no-reboot`.
- **Kondisi HP saat handoff**: di TWRP (adb `recovery`, root). `boot` berisi `boot_m3h_main.img` (loader; menyerahkan ke
  TWRP setelah WDT reset), `cache` berisi `pack_h.bin` (kernel MT6737T + ADT). Android TIDAK boot selama begini.
  (HP sempat tak terdeteksi beberapa saat; user mencolokkannya lagi.)

## 4. Alur kerja uji di HP (dari TWRP, root)
1. Bangun: `scripts/build_m3h.sh [KERNEL.macho]` -> `phase4/m3/out/boot_m3h_main.img` + `pack_h.bin` (+ `verify_kernpack.py` simulasi host).
2. `adb push` pack dan image ke `/tmp`, bandingkan md5 lokal vs HP, pastikan `readlink` partisi benar
   (`cache`->`/dev/block/mmcblk0p27`, `boot`->`/dev/block/mmcblk0p14`), `dd ... bs=4096 conv=fsync`, **baca-balik md5
   (count=ceil(N/4096), head -c N)**, `adb reboot`, tunggu `adb get-state`=recovery (~40-60 dtk; pass A image uji berjalan,
   WDT reset, pass B menyerahkan ke TWRP), `adb exec-out 'cat /proc/last_kmsg'`.
3. Skrip siap tempel ada di riwayat sesi; polanya: push->md5->dd->readback->reboot->poll->kmsg.

## 5. Hasil terbukti [observasi]
- eMMC PIO CMD17 (MSDC0 polling, menumpang state LK): hash cocok dengan backup; ~4 MB/s. CMD18 gagal (controller tersangkut sibuk;
  prioritas rendah). Pack J2PK (`scripts/mkpack.py`, `mkkernpack.py`) di awal cache. Turun EL2->EL1 dan lompat ke kode dari cache
  terbukti. `boot_args` rev 2 + ADT (kontrak diuji dengan `fakekern`, termasuk bug u64 tak rata: MMU-off butuh akses rata).
- **Loader Mach-O (M3h) terbukti di HP**: 8 segmen + ADT dimuat, hash cocok, boot_args di atas kernel, lompat ke entry PA 0x44098098.
- **CPUXGPT**: SMC `0x82000201` (a1=0x10200674,a2=0) lalu (a1=0x10200674,a2=0), (a1=0x10200670,a2=(ctl&~0x700)|0x100|1);
  CTL 0x0 -> 0x101; `CNTPCT` BEKU -> BERJALAN. CNTFRQ 13 MHz.
- **Build xnu-4903 di CI**: BCM2837 (baseline Pi 3, Cortex-A53) dan **MT6737T** (port kita) keduanya menghasilkan Mach-O arm64
  (8,1 MB; entry VA 0xfffffff007098098; __TEXT 0xfffffff007004000). Patch `ci/xnu4903/patches/0001-0005` (lingkungan build)
  + `0100-mt6737t-board.patch` (config MT6737T, GICv2 di `sleh_irq`: PPI 27/30 -> `rtclock_intr`, konsol ramoops, tbd_ops).
  Penting: xnu-4903 SUDAH mendukung BCM2837 sebagai cetakan Cortex-A53.

## 6. MASALAH SAAT INI
Kernel MT6737T dijalankan di HP (loader OK, counter OK) tetapi **tidak ada keluaran sama sekali** di ramoops, lalu WDT mereset.
Berarti hang/exception sebelum `serial_init` (di `start.s`, transisi MMU, `arm_vm_init`, awal `arm_init`). Tidak ada konsol di fase itu.
**[dugaan]** bug di boot paling awal (MMU/page table/asumsi memori), bukan di loader.

## 7. LANGKAH BERIKUTNYA (urut)
1. **QEMU untuk debug boot awal**: user diminta menjalankan `sudo apt install qemu-system-arm gdb-multiarch` (belum
   terpasang; sudo tak bisa dari agen). Harness: `scripts/qemu-j2.py` (belum ditulis): `qemu-system-aarch64 -M virt -cpu cortex-a53
   -m 1G` (RAM mulai 0x40000000 seperti HP), muat segmen pack dengan `-device loader,addr=...` (simulasi `verify_kernpack.py`),
   stub kecil `x0=boot_args; br entry` di EL1, `-s -S` + gdb + `-d int,guest_errors` untuk ESR/ELR/FAR dan baca string panic.
   Referensi: `../tools/qemu-sweet.py` (repo induk). GIC QEMU di 0x08000000 (beda dari HP): irrelevan untuk boot awal.
2. Alternatif tanpa QEMU: breadcrumb di `start.s` (MMU-off, tulis ke ramoops 0x43fce000 atau FB 0x7fafe000) via patch di
   `ci/xnu4903/patches/`, build CI (~10 mnt), uji HP.
3. Setelah kernel hidup: konsol ramoops/FB, `cpus=1`, GIC/timer tick, lalu IOKit platform driver minimal, `rootdev` HFS+ dari
   IPSW (M6), launchd.
4. Sisa tebakan di ADT: `chip-id` 0x8960, `bus/memory-frequency`; `stub libfirehose_kernel` (os_log kernel mati; stub
   `_Block_*`/`_NSConcrete*Block` bisa bermasalah saat runtime).
5. Opsional: salin backup ke disk lain; user menghapus `../phase4`.

## 8. Build/CI (GitHub Actions, repo svega-labs/ios-j2prime)
- Workflow `.github/workflows/xnu4903.yml` (`workflow_dispatch`: `machine_config` BCM2837|MT6737T, `kernel_config` RELEASE),
  `ci/xnu4903/build.sh`. **Runner `macos-15`** (Xcode 16, SDK 15; `macos-14` ditolak, `macos-13` antre >9 mnt). ~7-10 menit.
  Jalankan: `gh workflow run xnu4903.yml --repo svega-labs/ios-j2prime -f machine_config=MT6737T -f kernel_config=RELEASE`,
  tunggu `gh run watch ID --repo ... --interval 30` di background, lalu `gh run download ID -D /tmp/dir` (artifact ~80 MB, unduh di
  background; isi: `kernel.release.<mesin>.unstripped`, build.log, buildtree.tgz).
- Jebakan lingkungan yang sudah diperbaiki di `ci/xnu4903/`: `ARCH_STRING_FOR_CURRENT_MACHINE_CONFIG=arm64` (alat internal Apple),
  `WERROR=`, config RELEASE (CTF mati di ARM), assym via awk (clang baru cetak `.byte N`, label/direktif beda baris), header firehose
  dari libdispatch (+`#if OS_FIREHOSE_SPI`->`#if 1`), `MT_CORE_NFIXED`, `makekdebugevents.py` Py2->3, `availability.pl`,
  libplatform headers, stub libfirehose_kernel otomatis dari simbol Undefined. Kernel hasil: `kernel-src/built/*.unstripped`.
- Source xnu: `kernel-src/xnu-4903.270.47/` (tarball tag publik, sha256 099c1c50...; gitignored). Edit lewat salinan kerja lalu
  `diff -ruN a b` -> patch di `ci/xnu4903/patches/` (diterapkan `git apply` di CI).

## 9. Peta berkas
- `scripts/`: `build_m3.sh`(dasar), `build_m3h.sh`(loader Mach-O), `build_m3e/f.sh`, `mkpack.py`, `mkkernpack.py`, `verify_kernpack.py`,
  `mkadt_j2.py`, `check_adt_j2.py`, `mkboot_j2.py`, `kc_decompress.py`, `expected_*.py`, `backup_*.sh`.
- `phase4/m1b` (shim A32 + log ramoops + WDT), `m2` (konsol FB), `m3` (emmc.h, m3d/e/f/h_main.c, bootargs.h, stub/, fakekern/),
  `m4` (keluaran ADT), `M4-DESIGN.md`, `M5-PLAN.md`.
- Data lokal tak di-git: `bahan/ipsw-iphone6-1-12.5.8/` (BuildManifest, kernelcache, `n51ap.adt` dari DeviceTree N51AP asli, tak
  terenkripsi), `backups/`, `kernel-src/`.
- Layout fisik tetap: kernel `KERN_LOAD` 0x44004000 (PHYS_BASE 0x44000000, VIRT_BASE 0xfffffff007000000), kmeta scratch 0x43e00000,
  ADT/boot_args dihitung di atas kernel (extent 0x830000).
