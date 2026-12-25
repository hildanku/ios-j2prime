# HANDOFF - iOS di Samsung SM-G532G (J2 Prime / Grand Prime Plus)

Dibuat 2026-12-25 untuk sesi baru. Bahasa kerja dengan user: Indonesia.
Baca juga: `LOG.md` (kronologi lengkap), `PLAN.md`, `phase2/FINDINGS.md`,
`phase3/*.md`, `phase4/*.md`. Label: **[observasi]** = terukur/terbukti,
**[dugaan]** = belum terbukti. Git: HEAD `326fdbc`, 16 commit di depan `origin/main`
(remote `git@github.com:svega-labs/ios-j2prime.git`, PRIVATE), BELUM di-push.

## 1. Tujuan dan keputusan
- Menjalankan iOS di SM-G532G dengan kernel XNU hasil port + userland iOS asli.
- **Keputusan user: jalur B** = kernel `xnu-4903` (publik, apple-oss-distributions/xnu)
  + userland iPhone 5s (A7, 1 GB RAM) iOS 12.5.8 (16H88). Kernelcache iOS 12.5.8 =
  xnu-4903.272.5; tag publik terdekat 4903.270.47. ARM 32-bit baru ada di xnu-4570,
  iOS 9/10 tidak punya sumber ARM publik (itu sebabnya bukan jalur A).
- Rencana milestone (`phase4/PLAN.md`): M0 verifikasi (selesai) -> M1 AArch64 hello
  (selesai) -> M2 konsol layar (selesai) -> **M3 loader tahap-2 + driver eMMC
  (sedang)** -> M4 device tree/ADT MT6737T -> M5 patch XNU untuk Cortex-A53 -> M6 root
  HFS+, launchd, layar/sentuh/tombol.
- Repo induk `ios-project-j2` (proyek `ios-sweet`, Redmi Note 10 Pro, xnu-8796 + iOS 16.7)
  punya alat yang bisa dipakai ulang: `tools/mkadt.py`, `mkpayload.py`, `remotezip.py`,
  `xnu-cc.py`, `qemu-sweet.py`, `shim/` (konsol framebuffer), 84 patch xnu-8796.
  AGENTS.md repo induk: baca NOTES.md, catat milestone, JANGAN commit dump perangkat.

## 2. ATURAN KERJA (dari user dan pengalaman)
- **Semua berkas di SATU folder**: `/home/svega/Documents/projects/code/ios-project-j2/ios-rnd-for-j2-prime`
  (repo git sendiri, bersarang di repo induk). KESALAHAN yang pernah terjadi: shell
  berada di repo induk sehingga `phase4/m1b` tertulis di `ios-project-j2/phase4`. Selalu
  `cd` ke folder proyek / pakai path absolut. **Folder salah `ios-project-j2/phase4`
  masih ada di repo induk dan harus dihapus USER** (penghapusan diblokir pemeriksa
  keamanan): `rm -r /home/svega/Documents/projects/code/ios-project-j2/phase4`.
  `~/mtk-tools` (mtkclient + venv) satu-satunya yang masih di luar folder proyek.
- **Setiap tulis ke HP butuh izin user per langkah** ("Ya, tulis & reboot"): flash boot,
  dd ke boot, unlock, dll. Android TIDAK boleh dihapus tanpa persetujuan eksplisit.
- Privasi: serial HP, IMEI, `cordon=`/`connie=` di cmdline, dump mentah TIDAK boleh
  masuk git (`.gitignore`: backups/ bahan/ phase2/from-twrp/ phase4/*/out dll).
  Jangan menulis serial di LOG/commit/jawaban. `notes.txt` di folder proyek BUKAN
  buatan Claude: jangan disentuh/di-commit.
- Commit: akhiri pesan dengan `Co-Authored-By: Claude Sonnet 5.5 <noreply@anthropic.com>`.
  Jangan push tanpa diminta. Gaya jawaban: ringkas, jujur, bedakan observasi vs dugaan.
- Shell tool = **zsh**: `adb shell` dengan `*`/glob HARUS diberi kutip tunggal
  (`adb shell 'ls /dev/block/platform/*/*/by-name'`), variabel daftar tidak ter-split.

## 3. Perangkat (SM-G532G, codename grandpplte) [observasi]
- SoC MT6737T, 4x Cortex-A53, RAM ~1,37 GiB (0x40000000-0x9f5bffff terpecah), eMMC QN16BB
  7,28 GiB (MSDC0 0x11230000, HS400 8-bit), layar 540x960 panel s6d78a0x02 DSI,
  Android 6.0.1 32-bit (kernel 3.18 armv7l), bootloader LK, ATF ada, Vol Up user LEMAH.
- OEM unlocking dinyalakan (sys.oem_unlock_allowed=1). `warranty_bit` sudah 1.
- Firmware stok (ARF3, region XID) ada di `bahan/rom/`; boot/recovery stok diekstrak di
  `bahan/stock-boot-recovery/` (boot.img sha256 3bd3e881...). TWRP tidak resmi
  3.6.1_9 di `bahan/twrp/extracted/recovery.img` (sha256 df6db460...).
- Partisi penting: boot = `/dev/block/mmcblk0p14` (16 MiB), recovery p17? (by-name `recovery`;
  TWRP juga ada di recovery), userdata p29 (~3,6 GiB). PIT/GPT di `backups/20261225/`.
- Backup (read-only, md5 terverifikasi) dua salinan: `backups/20261225/` dan
  `backups/salinan-2/20261225/`: nvram nvdata EFS proinfo seccfg lk protect1/2 secro para
  PERSISTENT STEADY PARAM keystore omekeystore efuse tee1 md1img md1dsp BOTA0-2 RESERVE2
  + mmcblk0boot0 (preloader) boot1 + GPT. Berisi IMEI: jangan dibagikan. Belum ada salinan
  di disk lain (user sebaiknya menyalin). Kernel source komunitas dipakai via `gh api`
  (repo SubZero7748/android_kernel_samsung_grandppltedx), tidak diunduh.
- BROM MediaTek via mtkclient GAGAL (handshake gagal; hanya preloader 0e8d:2000 muncul).
  Jalur yang dipakai: Download mode + Heimdall + TWRP.

## 4. Alamat dan fakta kunci [observasi kecuali ditandai]
| Hal | Nilai |
| --- | --- |
| LK memuat "kernel" | 0x40004000 (boot.img kernel_addr), ramdisk 0x44000000, tags 0x4e000000, page 2048, cmdline stok `bootopt=64S3,32N2,32N2` |
| Argumen LK ke shim | r0=0, r1=0x1a4f, r2=0x48000000 (pointer DT) |
| Boot shim | SMC 0x82000200 (MTK_SIP_KERNEL_BOOT_AARCH32), r1=alamat AArch64 -> 0x40008000. Berhasil. CPU masuk **EL2**, MPIDR 0x80000000, SCTLR_EL1=0x30c00820 (MMU mati) |
| Log tanpa UART | zona console ramoops `0x43fce000` (0x10000, header 12 B: sig 0x43474244 'DBGC', start, size). Kernel ini punya DUA zona console (cprz di 0x43fce000, bprz di 0x43fde000). Dibaca dari TWRP: `/proc/last_kmsg` / `/sys/fs/pstore/console-ramoops` |
| State word / mailbox | 0x43f10000 (magic 'J2P1' = 0x4a325031), mailbox r0-r2 di 0x43f10010 |
| Watchdog TOPRGU | 0x10212000 (dari DT, BUKAN 0x10007000). MODE 0x00 (key 0x22000000, EN=1, EXTEN=4, DDR_RESERVE=0x80), LENGTH 0x04 = ((detik*64)<<5)\|8, RESTART 0x08 (0x1971), SWRST 0x14 (0x1209). **Timeout maks ~31 dtk** (field 11 bit; 90 dtk terpotong jadi 26) |
| Layar | scanout = OVL0 (0x14007000) **layer 3**, ADDR **0x7fafe000**, pitch 2160 B (540 px), ARGB8888 little-endian (0xffff0000 = merah). Layer 0 = 0x7f900000 pitch 2176. RDMA0 0x14008000 direct link. fb_base LK = 0x7f900000, vram 7 MiB |
| MSDC0 (eMMC) | 0x11230000; CMD17_RAW=0x2000891, CMD13_RAW=0x8d; CFG=0x02000299, SDC_CFG=0x04020000 (8-bit), kartu state tran, RCA=1 |
| Timer | CNTFRQ = 13 MHz. **CNTPCT diduga BEKU di tahap ini [dugaan]** -> JANGAN pakai untuk timeout/loop (lihat bagian 6) |
| ATF reserved | 0x43000000-0x4302ffff dan 0x9f5c0000-0x9fffffff (jangan disentuh); consys 0x7f800000 |
| Periferal lain | UART0 0x11002000 (konsol dimatikan LK: printk.disable_uart=1), GIC 0x10220000, MUIC S2MU005 (UART via micro-USB JIG 523k/619k, rustproof=on, belum dicoba), i2c 0x11007000.. |

## 5. Struktur folder dan alat
- `scripts/`: `build_m1b.sh`, `build_m2.sh [m2_main|regdump]`, `build_m3.sh`,
  `mkboot_j2.py` (ganti kernel saja di boot.img templat; ramdisk/DT/trailer utuh),
  `kc_decompress.py` (kernelcache complzss, verifikasi Adler-32), `expected_fnv.py`,
  `backup_parts.sh`, `backup_extra.sh`.
- `phase4/m1b/` (common.h, shim.c, start32.S, start64.S, hello64.c): shim A32 + log ramoops +
  WDT + chainload TWRP. `phase4/m2/` (console.h konsol framebuffer, m2_main.c, regdump.c,
  font.h). `phase4/m3/` (emmc.h pembaca eMMC PIO polling, m3_main.c, expected_lba0_15.txt).
- **Rancangan image uji**: kernel blob = shim A32 @0x0000 + program A64 @0x4000 + **zImage
  TWRP @0x20000**; ramdisk/DT/trailer = milik TWRP. Alur: pass A (state word != magic): log,
  set state, pasang WDT, SMC ke A64; A64 jalan, WDT mereset (reset warm, DRAM dipertahankan
  via DDR_RESERVE); pass B (state == magic): hapus state, lompat ke zImage TWRP
  (r0-r2 dari LK). Hasil dibaca dari TWRP.
- Build tool: clang 14 + binutils-aarch64-linux-gnu + binutils-arm-none-eabi (terpasang).
  `~/mtk-tools/venv/bin/mtk` (mtkclient, tidak dipakai lagi). heimdall 1.4.2, adb, gh.

## 6. PELAJARAN KERAS (jangan diulang)
1. **Jangan pakai CNTPCT/arch timer untuk timeout atau loop tunggu**; jangan `wdt_kick()` di
   loop yang bergantung counter: M3 langkah 1 macet selamanya (HP tidak reset). Pakai batas
   iterasi MMIO dan jeda tampilan lewat WDT keras (<=30 dtk, tanpa kick). Fix sudah di kode
   (emmc.h SPIN_*, m3_main.c), tapi **belum terbukti di HP**.
2. **Mencabut baterai = DRAM mati = log ramoops hilang.** Restart uji: `adb reboot` dari TWRP.
3. **Charger mode**: HP yang dinyalakan karena USB dicolok menampilkan logo petir baterai dan
   TIDAK menjalankan image. Nyalakan dengan **tahan Power dulu sampai logo Samsung, baru
   colok USB**.
4. Baca-balik `dd`: image 14839824 B = 3623 blok penuh + 16 B; pakai `count=$(( (N+4095)/4096 ))`
   lalu `head -c N`. Bandingkan md5 dengan lokal sebelum `adb reboot`.
5. WDT: 90 dtk terpotong 26 dtk (lihat tabel). Sudah ada `_Static_assert(WDT_SECONDS<=30)`.
6. Foto layar HP selalu miring: ukur geometri lewat register, bukan dari foto.
7. Satu run uji yang hasilnya "kosong" belum tentu kegagalan kode (baterai dicabut, charger mode).

## 7. Cara kerja (workflow)
- Image uji ke HP (HP di TWRP, root): `adb push IMG /tmp/boot_new.img`; cek md5; pastikan
  `adb shell 'readlink -f /dev/block/platform/*/*/by-name/boot'` = `/dev/block/mmcblk0p14`;
  `dd if=/tmp/boot_new.img of=/dev/block/mmcblk0p14 bs=4096 conv=fsync`; baca-balik; `adb reboot`;
  tunggu `adb get-state` = recovery (~35-60 dtk); `adb exec-out 'cat /proc/last_kmsg'`.
- Dari nol / pemulihan: Download mode (Vol Down+Home+Power, lalu Vol Up), lalu
  `heimdall flash --boot FILE --no-reboot` (kadang gagal "Protocol initialisation": restart
  Download mode dan ulangi). TWRP di `boot` memberi shell root; Android TIDAK akan boot selama
  `boot` berisi TWRP/image uji (boot stok ada di `bahan/stock-boot-recovery/boot.img`).
- Rilis hasil ke LOG.md tiap milestone; commit tiap langkah.

## 8. Hasil per milestone
- M0: lihat `phase4/M0-RESULT.md` (IPSW iPhone6,1 12.5.8, kernelcache xnu-4903.272.5, hanya
  BuildManifest+kernelcache diambil via range request).
- M1/M1b: AArch64 berjalan di EL2; `phase4/M1b-RESULT.md`.
- M2: konsol tampil di layar (foto user). Geseran ~60 px dijelaskan: buffer saya 3840 px
  sebelum buffer layer 3; fix FB0=0x7fafe000. Foto M3 menunjukkan teks rapi di tepi kiri
  (fix terbukti). `phase4/M2-RESULT.md`.
- M3 langkah 1 (foto user): 16/16 sektor OK, CMD13 R1=0x900 (tran, ready), LBA1 = "EFI PART"
  (20494645 54524150 00010000 00000200). **Hash per sektor belum dibandingkan** dengan
  `phase4/m3/expected_lba0_15.txt` (butuh log RAM dari TWRP). Setelah tes HP tidak keluar
  dari layar (bug counter di atas).

## 9. KONDISI HP SAAT HANDOFF (belum jelas)
- Image di `boot`: `phase4/m3/out/boot_m3_main.img` versi perbaikan (sha256 fdbab24f9eeb5662...),
  di-flash via Heimdall 15:0x. Setelah itu HP menampilkan **logo petir baterai (charger
  mode)** dan **tidak muncul di adb/USB**; user mencabut/memasang baterai tetapi HP tetap
  tidak masuk TWRP. User sedang tidak di depan komputer. Penyebab belum diketahui:
  (a) charger mode karena urutan USB/Power, atau (b) image tes bermasalah lagi.
- Rencana pemulihan yang disarankan: Download mode (satu-satunya langkah butuh Vol Up),
  flash **TWRP biasa** `bahan/twrp/extracted/recovery.img` ke `boot`
  (`heimdall flash --boot ... --no-reboot`), nyalakan dengan Power dulu baru USB, pastikan
  TWRP stabil, lalu jalankan lagi tes M3 perbaikan lewat dd dan baca log (cek baris
  "counter BERJALAN/BEKU", hash LBA0-15 vs expected_lba0_15.txt).

## 10. Langkah berikutnya
1. Pulihkan TWRP (bagian 9), verifikasi tes M3 perbaikan + bandingkan hash sektor.
2. M3 lanjut: baca banyak sektor (CMD18/loop CMD17) + ukur kecepatan; pilih lokasi image
   XNU/ADT/ramdisk di eMMC (keputusan user; jangan hapus Android tanpa izin); loader
   tahap-2 yang memuat ke RAM, turun EL2->EL1, lompat ke kernel.
3. M4 (bisa dikerjakan offline tanpa HP): ADT untuk MT6737T dengan `tools/mkadt.py` repo
   induk; sumber alamat = `phase2/from-twrp/device-tree/` (DT Linux hidup, di-.gitignore)
   dan `phase2/FINDINGS.md`.
4. M5: patch xnu-4903 untuk Cortex-A53 generik, PSCI v0.1 (SMP), GIC 0x10220000, timer
   (counter bermasalah: cek CPUXGPT), konsol layar/ramoops sebagai log.
5. Opsional: salin backup ke disk lain; user menghapus folder salah di repo induk; push ke
   GitHub bila diminta; MUIC JIG UART (butuh USB-UART berlevel benar) bila log RAM kurang.
