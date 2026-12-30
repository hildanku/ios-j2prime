# Log J2 Prime

Format: tanggal - fase - perintah/aksi - hasil. Tandai **[observasi]** atau
**[dugaan]**.

## 2026-12-25
- Folder dan rencana dibuat.
- Fase 0, perintah adb baca-saja dijalankan (perangkat terdeteksi via adb).
  **[observasi]**
  - Model `SM-G532G`, device `grandpplte` (Galaxy Grand Prime Plus / J2 Prime),
    bootloader `G532GDXS1ARF3`, Android 6.0.1 (SDK 23), patch 2018-06-01.
  - SoC `MT6737T` (ro.hardware mt6735). Board string: "Samsung GrandPrimePlus
    LTE CIS rev04 board based on MT6737T".
  - CPU: 4x Cortex-A53 (part 0xd03), tetapi kernel Android **32-bit**:
    `Linux 3.18.19 armv7l`, `CPU architecture: 7`, abilist armeabi-v7a,armeabi.
  - RAM: MemTotal 1440820 kB (~1,37 GiB). Bebas hanya ~350 MB saat Android jalan.
  - Penyimpanan: eMMC `mmcblk0` 7634944 kB (~7,3 GiB), 29 partisi; userdata =
    mmcblk0p29 (~3,6 GiB), system = p26 (~3 GiB).
  - Partisi bernama (by-name): BOTA0-2, EFS, PARAM, PERSISTENT, RESERVE2,
    STEADY, boot, cache, efuse, hidden, keystore, **lk**, md1dsp, md1img,
    nvdata, nvram, omekeystore, para, proinfo, protect1, protect2, recovery,
    **seccfg**, secro, system, tee1, userdata. (Bootloader MediaTek = LK;
    status kunci biasanya di seccfg.)
  - `sys.oem_unlock_allowed = 0`; `ro.boot.warranty_bit = 0`.
    `ro.boot.flash.locked` dan `verifiedbootstate` kosong.
  - `/proc/cmdline` tidak bisa dibaca tanpa root (Permission denied).
  - Toggle "OEM unlocking" ada di Developer options, tetapi posisinya MATI
    (laporan user). Belum diketahui apakah bisa dinyalakan.
- **[dugaan]** Dengan kernel 32-bit dan RAM ~1,4 GiB, target iOS 9/10 armv7
  tetap yang paling masuk akal; perlu diuji apakah kernel kita bisa jalan di
  AArch32 sejak boot atau harus beralih ke AArch64 dari LK.
- Toggle "OEM unlocking" dinyalakan user; `sys.oem_unlock_allowed` = 1
  **[observasi]**. Bootloader BELUM di-unlock (toggle hanya mengizinkan).
- Belum dilakukan (toggle sudah, sisanya belum): coba nyalakan toggle OEM unlocking; kernel source Samsung
  (opensource.samsung.com untuk SM-G532G); cek mtkclient/BROM; UART.

### Pengukuran ulang (perintah Fase 0 dijalankan lagi) **[observasi]**
- Sama seperti sebelumnya: SM-G532G / grandpplte, Android 6.0.1, patch
  2018-06-01, bootloader G532GDXS1ARF3, MT6737T (mt6735), abilist
  armeabi-v7a,armeabi, kernel `3.18.19 armv7l`, MemTotal 1440820 kB,
  `ro.boot.warranty_bit=0`, `sys.oem_unlock_allowed=1`.
- Tambahan: `ro.secure=1`, `ro.debuggable=0`, `ro.oem_unlock_supported`
  kosong. adb tetap `uid=2000(shell)` (tidak ada root).
- `ro.boot.flash.locked` dan `ro.boot.verifiedbootstate` tetap kosong.
- Perbedaan yang tidak penting: `/proc/cpuinfo` kali ini hanya menampilkan 2
  core (CPU hotplug saat idle; sebelumnya 4). MemFree berubah (44 MB vs 92 MB,
  MemAvailable ~447 MB); itu fluktuasi memori Android.
- Glob `/dev/block/platform/*/by-name` gagal pada percobaan ini karena hanya
  jalur pertama yang dicoba. Daftar by-name dari percobaan pertama masih
  berlaku (jalur lain: `/dev/block/platform/*/*/by-name`).
- `/proc/cmdline` tetap tidak terbaca tanpa root.
- Alat di PC: ada `adb`, `fastboot`; belum ada `heimdall`, `mtkclient`.
  Ruang `/home` sisa ~15 GB (96% terpakai); dump eMMC (~7,3 GiB, dua
  salinan) sebaiknya ke disk lain.
- Status: Fase 0 selesai. Belum ada perubahan apa pun di HP.

## 2026-12-25 (lanjutan)
- Commit `5759b13` (LOG.md) di-push ke svega-labs/ios-j2prime. **[observasi]**
- mtkclient tidak ada di PyPI. Di-clone dari github.com/bkerler/mtkclient
  (commit f591dcf, 2026-11-25) ke `~/mtk-tools/src`, dipasang ke venv
  `~/mtk-tools/venv` (di luar repo). `~/mtk-tools/venv/bin/mtk --help` jalan.
  **[observasi]**
- Belum: aturan udev (`~/mtk-tools/src/Setup/Linux/*.rules`, butuh sudo ke
  /etc/udev), belum ada koneksi BROM, belum ada dump. User termasuk grup
  `plugdev`; grup `dialout` belum terkonfirmasi.
- Aturan udev `/etc/udev/rules.d/52-mtk.rules` dipasang user (hanya
  `SUBSYSTEM=="usb", ATTR{idVendor}=="0e8d", TAG+="uaccess"`) dan udev
  di-reload. **[observasi]** Hapus file itu untuk membatalkan.

## 2026-12-25 (BROM gagal, pindah ke jalur Odin/TWRP)
- **[observasi]** mtkclient: Handshake gagal pada semua percobaan (Vol Up+Down,
  --crash, `mtk crash`); sekali Kamakiri jalan tapi "Error on sending payload".
  Pemantau udev: dengan Vol Up+Down HP muncul sebagai `0e8d:2000` (MT65xx
  Preloader), lalu hilang lagi; `0e8d:0003` (BROM) tidak pernah muncul.
  ModemManager sudah dimatikan; port USB langsung. Tidak ada tulis ke HP.
- **[dugaan]** BROM lewat tombol tidak tersedia di HP ini; alternatif: test
  point (bongkar HP) atau Odin + TWRP.
- Rencana: flash TWRP lewat Download mode (Heimdall di Linux dulu; cadangan:
  Odin di Windows fisik atau VM VirtualBox), lalu backup partisi (nvram,
  nvdata, efs, proinfo, seccfg, dll.) dari TWRP dengan `dd` via adb.
- TWRP diunduh (izin user) ke `~/twrp-j2prime/` (di luar repo): rilis GitHub
  almondnguyen/android_OTA tag TWRP-3.6.1_9-grandpplte, file
  `TWRP-3.6.1_9-grandpplte-20220313.tar`, 14714880 byte, sha256
  `db10c2a7513f25522e4917da36285552e62e4093adddd16f2436bfc7a4dce934`;
  isinya satu berkas `recovery.img` (14708752 byte). Build tidak resmi,
  tanpa checksum dari penulis. **[observasi]**
- Belum dilakukan: pasang heimdall, `heimdall detect`, flash apa pun.

## 2026-12-25 (Download mode + Heimdall)
- **[observasi]** HP di Download mode terdeteksi `04e8:685d`; `heimdall detect`
  = Device detected; `heimdall v1.4.2 print-pit --no-reboot` (dijalankan user)
  berhasil: session OK, PIT diunduh, 34 entri, tanpa error.
- PIT (satuan blok 512 byte): BOOTLOADER/preloader.img (8192), nvram (16384),
  lk (4096), secro, **seccfg** (1024), efuse, tee1, EFS, nvdata, PARAM,
  **recovery** (offset 180224, **32768 blok = 16 MiB**, recovery.img), boot
  (32768), md1img, md1dsp, keystore, omekeystore, proinfo, para, PERSISTENT,
  STEADY, protect1/2, system (6307840), cache, hidden, userdata, SGPT.
- TWRP diekstrak ke `~/twrp-j2prime/extracted/recovery.img` (14708752 byte,
  muat di partisi recovery 16 MiB). Belum ada flash.
- **[observasi]** Flash TWRP: percobaan 1 `heimdall flash --recovery ...` gagal
  "Protocol initialisation failed" (tanpa tulis; sesi print-pit sebelumnya).
  Setelah Download mode di-restart, percobaan 2 berhasil: "recovery upload
  successful" (100%), `--no-reboot`. Recovery stok TIDAK dibackup sebelumnya.
- Belum diverifikasi: apakah TWRP benar-benar boot (Vol Up+Home+Power tepat
  setelah mati) dan apakah `adb shell id` di TWRP = root.
- **[observasi, laporan user]** `adb reboot recovery` setelah boot Android
  -> layar "No command" lalu menu recovery STOK Samsung (MMB29x): Reboot
  system now, Reboot to bootloader, Apply update from ADB/sdcard, Wipe data,
  Wipe cache, Mount /system, View recovery logs, Power off. Log recovery:
  "No support single-sku", "Supported API: 3", "Manual Mode", "Applying
  multi csc", **CSC code: XID** (Indonesia), "Verify for dm-verity hash tree".
  => TWRP tertimpa recovery stok setelah boot Android (atau tidak menetap).
  Tombol Vol Up user lemah tapi masih bisa dipakai (Download mode / menu).
- **[dugaan]** Perlu masuk TWRP dari Download mode tanpa boot Android.

## 2026-12-25 (firmware stok)
- **[observasi]** Firmware stok diunduh user (SamFw) ke `bahan/rom/` (di dalam
  folder repo tapi di-.gitignore): `SAMFW.COM_SM-G532G_XID_G532GDXS1ARF3_fac.zip`
  (1500102203 byte, sha256
  `a2dbdcc9a63ec6669faea82ed3d232e386e5b6fc38a63519307eb53607003389`),
  berisi BL/AP/CP/CSC/HOME_CSC. Versi AP/BL = G532GDXS1ARF3 (sama dengan HP).
- Dari AP diekstrak ke `~/firmware-j2prime/stock-boot-recovery/` (di luar
  repo): `boot.img` 9963792 byte sha256 `3bd3e881...853a`, `recovery.img`
  11561232 byte sha256 `0695ccab...3eee`, `secro.img` 135424 byte. Keduanya
  berheader ANDROID!, muat di partisi 16 MiB. Ini jalan pulang untuk boot dan
  recovery stok.
- Tutorial video (via ringkasan user): flash TWRP di Odin lalu **cabut dan
  pasang baterai** sebelum Vol Up+Home+Power. J2 Prime punya baterai lepas.
- **[observasi]** Kombinasi tombol (termasuk lepas-pasang baterai) gagal masuk
  TWRP; Vol Up user lemah. Opsi 2: TWRP (`recovery.img` dari tar) di-flash ke
  partisi **boot** dengan `heimdall flash --boot ... --no-reboot` -> "boot
  upload successful" (100%). Partisi `recovery` juga berisi TWRP.
  boot stok untuk pemulihan: `~/firmware-j2prime/stock-boot-recovery/boot.img`
  (sha256 3bd3e881...853a). Pemulihan: Download mode -> `heimdall flash --boot
  <boot.img stok>`. Android TIDAK akan boot selama TWRP ada di boot.
- Belum diverifikasi: apakah HP boot ke TWRP dari partisi boot.

## 2026-12-25 (TWRP boot + backup)
- **[observasi]** HP boot ke TWRP 3.6.1_9-0 dari partisi `boot` tanpa tombol.
  `adb devices` awalnya kosong; setelah `adb kill-server && adb start-server`
  status `recovery`. `adb shell id` = uid=0(root).
- Backup read-only (`adb exec-out cat /dev/block/platform/*/by-name/<p>`) ke
  `~/backup-j2prime/20261225/` (di luar repo), md5 perangkat = md5 lokal untuk
  semua: nvram, nvdata, EFS, proinfo, seccfg, lk, protect1, protect2, secro,
  para, PERSISTENT, STEADY, PARAM, keystore, omekeystore, efuse, tee1, md1img,
  md1dsp, BOTA0-2, RESERVE2 (total 157 MB). `MANIFEST.txt`, `SHA256SUMS.txt`,
  `partitions.txt` di folder itu. Dump berisi data unik HP (IMEI, kalibrasi):
  JANGAN di-commit.
- Belum: salinan kedua di disk lain; kembalikan boot stok bila ingin Android.
- **[observasi]** Backup tambahan: `mmcblk0boot0` (4 MiB, berisi data = preloader
  MediaTek; md5 5a3106b9...), `mmcblk0boot1` (4 MiB, semua nol),
  `mmcblk0_first1MiB.bin` (GPT/PGPT). md5 perangkat = md5 lokal. Sebelumnya
  preloader TERLEWAT di daftar by-name. Total 166 MB, 29 berkas.
- Salinan kedua: `ios-rnd-for-j2-prime/backups/20261225/` (sha256 -c: 0 gagal).
  Folder `backups/` di-.gitignore (repo GitHub svega-labs/ios-j2prime = PRIVATE,
  tapi dump berisi IMEI/kalibrasi sehingga tidak di-commit). Kedua salinan masih
  di disk yang sama (/home); belum ada salinan di disk lain.
- Belum dibackup (sengaja): system, userdata, cache, hidden, boot/recovery
  (boot/recovery stok ada di firmware `bahan/rom`).

## 2026-12-25 (rapikan + Fase 2 awal)
- Semua berkas dikumpulkan di folder ini (permintaan user): `bahan/` (firmware,
  driver, `twrp/`, `stock-boot-recovery/`), `backups/20261225` + `backups/salinan-2`
  (keduanya sha256 -c: 0 gagal), `scripts/` (skrip backup), `phase2/`.
  Jalur lama `~/twrp-j2prime`, `~/firmware-j2prime`, `~/backup-j2prime` sudah
  tidak ada; semua perintah di entri sebelumnya yang memakai jalur itu sekarang
  berarti `bahan/twrp`, `bahan/stock-boot-recovery`, `backups/`.
  Masih di luar folder: `~/mtk-tools` (venv tidak bisa dipindah tanpa dibuat ulang).
- Fase 2 (hanya baca dari TWRP): lihat `phase2/FINDINGS.md`. Ringkas: UART0
  0x11002000 ada tapi console dimatikan bootloader; RAM mulai 0x40000000;
  device tree hidup sudah ditarik; warranty_bit sekarang 1; `/proc/last_kmsg` ada.
- Serial HP sempat tercetak di output tool (grep dmesg); tidak ditulis ke berkas
  yang dilacak git.
- **[observasi]** Cek MUIC lewat TWRP: chip Samsung S2MU005, `uart_path(AP)`,
  `/sys/class/sec/switch/uart_en`=0, adc=0x1f (USB). Tidak ada penulisan sysfs.
  Dugaan UART via kabel JIG belum diverifikasi; detail di phase2/FINDINGS.md.
- **[observasi]** Kernel source G532G komunitas (repo SubZero7748, dibaca lewat
  gh api, tidak diunduh) mengonfirmasi: JIG UART OFF (523k, ADC 0x1c) / ON (619k,
  0x1d) mengarahkan D-/D+ ke UART AP, KECUALI rustproof aktif; HP ini rustproof
  on (`uart_en`=0). `echo 1 > /sys/class/sec/switch/uart_en` (runtime) mematikan
  rustproof. TX/RX dan level tegangan belum diketahui. Detail: phase2/FINDINGS.md.
- **[observasi]** last_kmsg: hanya header (boot normal). RAM console
  0x43f00000 (64K), ramoops 0x43f10000 (896K, console 64K), minirdump 0x43ff0000.
  TWRP tanpa /dev/mem; pstore kosong. Rencana: tes persistensi DRAM dengan panic
  terkendali di TWRP (menunggu izin user).
- **[observasi]** Tes panic terkendali di TWRP berhasil: HP reset sendiri,
  kembali ke TWRP ~18 s, pstore berisi console-ramoops (65524 B) + dmesg-ramoops;
  last_kmsg 65570 B. DRAM di area ramoops bertahan melewati reset. Jalur log
  tanpa UART valid. Detail di phase2/FINDINGS.md.

## 2026-12-25 (Fase 3 riset)
- **[observasi]** Sumber XNU publik: ARM 32-bit baru ada di xnu-4570 (osfmk/arm,
  92 berkas, lengkap); xnu-3248 (iOS 9) dan xnu-3789 (iOS 10) TIDAK punya ARM.
  xnu-4903 punya arm + arm64 + config bcm2837 (Pi 3). `lk.bin` stok tanpa
  string dukungan kernel 64-bit. Detail + dua jalur (A 32-bit / B 64-bit) di
  `phase3/RESEARCH.md`. Belum ada keputusan target.
- **[observasi]** Riset AArch64: proyek `bootshim-mt6735` (MIT) menyebut Galaxy
  Grand Prime+ (MT6737T) sebagai perangkat dengan bootloader tanpa mode switch;
  shim 625 byte memanggil SMC 0x82000200 ke ATF untuk memulai AArch64 di alamat
  tertentu. Alamat shim 0x40004000 = kernel_addr boot.img stok HP ini; ATF terbukti
  ada (atf-reserved-memory, PSCI v0.1). Framebuffer LK: 0x7f900000 (7 MiB).
  Belum diuji di HP. Detail: `phase3/AARCH64.md`.
- **Keputusan user: jalur B (arm64, xnu-4903 + userland iPhone 5s iOS 12.5.x).**
  Rencana bring-up di `phase4/PLAN.md` (M0-M6). Langkah berikutnya: M0 verifikasi
  kernelcache (hanya baca), lalu M1 hello AArch64 (menulis `boot`, perlu izin).

## 2026-12-25 (M0 selesai)
- **[observasi]** M0: iPhone 5s iOS 12.5.8 (16H88), kernelcache = xnu-4903.272.5
  (Mach-O arm64, dekompres complzss lolos Adler-32). Sumber publik terdekat:
  xnu-4903.270.47. Hanya BuildManifest + kernelcache yang diambil (range request).
  Detail: `phase4/M0-RESULT.md`. Alat baru: `scripts/kc_decompress.py`.

## 2026-12-25 (M1 dibangun, belum di-flash)
- **[observasi]** Shim A32 (144 B) + hello64 A64 (104 B) + `scripts/mkboot_j2.py` +
  `scripts/build_m1.sh`; `boot_m1.img` 3.146.000 B. Diverifikasi: disassembly
  (smc 0x82000200 -> 0x40008000), perbandingan dengan boot.img stok (ramdisk,
  DTBH, trailer, cmdline, alamat identik; hanya kernel_size dan id berubah),
  build deterministik. Perbaikan: r4 dimuat ulang setelah SMC. cmdline stok
  `bootopt=64S3,32N2,32N2`. Belum di-flash; butuh izin (menimpa `boot`/TWRP).
  Detail dan tabel hasil di `phase4/m1/README.md`.
- **[observasi]** M1: `boot_m1.img` (sha256 28de5502...) di-flash ke `boot` dengan
  `heimdall flash --boot ... --no-reboot` -> "boot upload successful". TWRP di
  `boot` tergantikan. Hasil layar: menunggu laporan user.

## 2026-12-25 (M1b dibangun, belum di-flash)
- **[observasi]** M1 (layar saja) dua kali layar hitam, tidak informatif -> M1b:
  log ke ramoops + reset warm (TOPRGU 0x10212000 dari DT) + chainload zImage
  TWRP. Kernel ini punya dua zona console, cprz di 0x43fce000. Image
  `phase4/m1b/out/boot_m1b.img` 14.839.824 B; verifikasi lengkap di
  `phase4/M1b-DESIGN.md`. Kesalahan saya: sempat menulis berkas ke
  `ios-project-j2/phase4/m1b` (repo induk); disalin ke folder proyek, folder
  salah di repo induk harus dihapus user (hapus diblokir pemeriksa keamanan).
- **[observasi]** M1b: `boot_m1b.img` (sha256 608a5df6...) di-flash ke `boot` ->
  "boot upload successful" (`--no-reboot`). Menunggu HP kembali ke TWRP untuk
  membaca pstore.

## 2026-12-25 (M1b BERHASIL)
- **[observasi]** AArch64 berjalan: SMC 0x82000200 sukses, CurrentEL=EL2, MPIDR
  0x80000000, LK r1=0x1a4f r2=0x48000000. Log dibaca dari console-ramoops
  (0x43fce000). Percobaan 1 gagal karena baterai dicabut (DRAM hilang);
  percobaan 2 (`adb reboot` saja) berhasil. Detail: `phase4/M1b-RESULT.md`.

## 2026-12-25 (M2 dibangun, belum di-flash)
- **[observasi]** M2 = konsol teks 540x960 + uji geometri (bingkai, penggaris,
  batang warna, teks 1x/2x/3x) digambar ke 3 kemungkinan buffer (0x7f900000 +
  k*2073600), warna dengan alpha 0xff, nilai LK dititip shim lewat mailbox
  0x43f10010, tunggu ~45 dtk (timer cntpct) lalu reset warm; WDT 90 dtk sebagai
  jaring pengaman. Font disalin dari repo induk. Image `phase4/m2/out/boot_m2.img`
  14.839.824 B; diverifikasi: tanpa instruksi SIMD, ramdisk/DT/trailer/zImage TWRP
  identik dengan templat. M1b tetap terbangun. Belum di-flash.
- **[observasi]** M2 ditulis ke `boot` dari TWRP: `adb push` + `dd bs=4096`
  ke /dev/block/mmcblk0p14 (14839824 B, md5 65862331...). Verifikasi baca-balik
  lolos (dua pembacaan independen). Catatan: percobaan baca-balik pertama salah
  karena count=3623 kurang 16 B; bukan kerusakan data. Lalu `adb reboot`.
- **[observasi]** Run M2 (v1): log `M2 A64 ran`, `CNTFRQ=0x00c65d40` (=13.000.000 Hz,
  timer sistem 13 MHz), `M2 drawn`; TIDAK ada `M2 reset` -> HP direset WDT lebih
  awal. Penyebab (bug saya): field timeout WDT hanya 11 bit (maks ~31 dtk), 90 dtk
  terpotong jadi 26 dtk. Perbaikan: `_Static_assert(WDT_SECONDS<=30)`, `wdt_kick()`
  di loop tunggu A64, WDT 20 dtk. M2 v2 dibangun (sha256 0d33a15d...), belum di-flash.
  Hasil visual layar belum dilaporkan user.

## 2026-12-25 (M2 terlihat di layar; geometri diukur lewat register)
- **[observasi]** Foto layar (user): M2 TAMPIL. Teks, bingkai putih, penggaris,
  batang warna terbaca; nilai benar (EL=2, MPIDR 80000000, r1 00001A4F, r2
  48000000, r0 0, CNTFRQ 00C65D40). Format piksel = ARGB8888 LE (dword 0xffff0000
  merah, 0xff0000ff biru). TAPI tampilan bergeser horizontal dan terbungkus:
  awal tiap baris ("J2", "EL", "MPI", "LK") muncul di tepi kanan di balik garis
  bingkai. Teks tegak, garis tepi lurus => pitch layar = 540 px (bukan 544);
  ada offset konstan (perkiraan kasar ~50 px, foto miring). Linux fb0:
  stride 2176 B (544 px), virtual 544x1920, mode 540x960 (itu setelan Linux,
  bukan LK).
- Rencana: baca register OVL0 (0x14007000) dan RDMA0 (0x14008000) yang diprogram
  LK (alamat dari `ddp_reg_pa_base` kernel G532G; offset: OVL L0_ADDR 0xf40,
  L0_PITCH 0x44, L0_SRC_SIZE 0x38, L0_CON 0x30; RDMA MEM_START 0xf00, PITCH 0x2c)
  untuk mendapat alamat/pitch scanout pasti. `phase4/m2/regdump.c` dibangun
  (`./scripts/build_m2.sh regdump`), belum dijalankan.
- **[observasi]** Dump register OVL0 (run regdump v1, last_kmsg hw_status 2): EN=1,
  ROI=0x03c0021c (540x960), SRC_CON=0x9 (layer 0 DAN layer 3 aktif), L0_CON=0x21ff,
  L0_PITCH=0x00ff0880 (pitch 2176 B = 544 px; byte 0xff = alpha), L0_ADDR=0x7f900000;
  RDMA0: GLOBAL=0x101, SIZE0=0x21c, SIZE1=0x3c0, MEM_CON/PITCH/START=0 (direct link).
  Kontradiksi dengan foto (teks tegak => pitch efektif 540): kemungkinan layer 3
  (aktif) yang terlihat; dump v2 membaca layer 0-3.
- **[observasi]** Dump 4 layer OVL0: layer 3 (di atas) ADDR=0x7fafe000 PITCH=2160 B
  (540 px), layer 0 ADDR=0x7f900000 PITCH=2176 B; layer 1,2 mati. Menjelaskan
  geseran ~60 px di foto (buffer saya 3840 px sebelum buffer layer 3). Konsol
  diperbaiki: FB0=0x7fafe000, NBUF=1 (`phase4/m2/console.h`). Detail di
  `phase4/M2-RESULT.md`. M2 dianggap selesai; lanjut M3 (eMMC) sesuai permintaan user.

## 2026-12-25 (M3 langkah 1 dibangun, belum di-flash)
- **[observasi]** Referensi driver: mt_dump.c (polling eMMC). `phase4/m3/emmc.h`
  (emmc_cmd, emmc_read1 PIO, fnv_words) + `m3_main.c` (log reg MSDC0, CMD13, baca
  LBA0..15 + hash). Nilai hash yang diharapkan dari backup:
  `phase4/m3/expected_lba0_15.txt` (`scripts/expected_fnv.py`). Image
  `phase4/m3/out/boot_m3_main.img` sha256 7fbd2a6f..., diverifikasi: CMD17_RAW
  0x2000891, tanpa SIMD, ramdisk/DT/trailer/zImage TWRP utuh. Rencana: `phase4/M3-PLAN.md`.
- **[observasi]** M3 langkah 1 di HP: foto layar (user) menunjukkan 16/16 sektor OK,
  ERR1=0, CMD13 R1=0x900 (state tran, ready), SDC_CFG=0x04020000 (bus 8-bit),
  MSDC_CFG=0x02000299, IOCON=0; LBA1 words 20494645 54524150 00010000 00000200 =
  "EFI PART" (GPT benar). Konsol tidak bergeser lagi (fix layer 3 terbukti).
  MASALAH: HP tidak keluar dari tes (layar tetap, adb/USB tidak muncul).
  **[dugaan, belum terbukti]** penyebab = bug saya: loop tunggu memakai CNTPCT sambil
  wdt_kick(); counter arch timer beku di tahap ini (CPUXGPT belum jalan?) sehingga loop
  abadi dan WDT terus di-kick. Konsisten dengan M2 v1 (tak pernah menulis "M2 reset").
  Perbaikan: semua timeout di emmc.h = batas iterasi; jeda tampilan lewat WDT keras
  (28 dtk, tanpa kick, tanpa loop counter); counter hanya dicatat sebagai diagnostik.
  Image baru `boot_m3_main.img` sha256 lihat bawah; butuh Download mode (Vol Up) untuk
  memulihkan karena image lama di `boot` tidak pernah reset sendiri.

## 2026-12-25 (handoff)
- Dibuat `HANDOFF.md` untuk sesi baru (konteks penuh, kondisi HP: charger mode / tidak masuk
  TWRP setelah flash M3 perbaikan, rencana pemulihan, pelajaran, alamat kunci).

## 2026-12-25 (pemulihan TWRP berhasil)
- **[observasi]** HP masuk Download mode (user), `heimdall flash --boot bahan/twrp/extracted/recovery.img
  --no-reboot` berhasil (sha256 df6db460...). Dinyalakan dengan Power dulu, USB belakangan: TWRP
  muncul, adb `recovery`, root, `boot` = /dev/block/mmcblk0p14. Penyebab "tidak muncul" sebelumnya
  tetap belum pasti (charger mode vs image M3); belum diuji ulang.
- Berikutnya: dd `boot_m3_main.img` (sha256 fdbab24f...) dari TWRP, setelah izin user, lalu baca log.

## 2026-12-25 (M3 langkah 1 TERBUKTI di HP)
- **[observasi]** Image `boot_m3_main.img` (sha256 fdbab24f...) di-dd dari TWRP ke mmcblk0p14, baca-balik md5
  cocok. Setelah `adb reboot`, HP keluar sendiri ke TWRP (~40 dtk): perbaikan "tanpa counter, WDT keras" bekerja.
- **[observasi]** last_kmsg: "counter BEKU" (CNTPCT beku di tahap ini: dugaan sebelumnya terkonfirmasi untuk
  pembacaan ini), CMD13 R1=0x900 (tran), MSDC_CFG=0x02000299, 16/16 sektor err=0, first_err=0.
  Hash FNV LBA0-15 SAMA PERSIS dengan `phase4/m3/expected_lba0_15.txt` (dari backup). LBA1 = "EFI PART".
  => Pembaca eMMC PIO polling kita membaca data benar. Penyebab tidak muncul di adb sebelumnya = kemungkinan
  besar charger mode (USB dicolok saat menyalakan) karena image kini jalan normal; belum 100% pasti.
- Berikutnya (M3 langkah 2): baca banyak sektor (loop CMD17 / CMD18), ukur kecepatan (tanpa CNTPCT: ukur lewat
  jumlah iterasi atau waktu dinding dari hasil WDT), lalu keputusan lokasi image XNU/ADT/ramdisk di eMMC.

## 2026-12-25 (M3 langkah 2: CMD17 multi-sektor terbukti, CMD18 gagal)
- Image `boot_m3b_main.img` (sha256 ea524a1a... md5 ea524a1a; di-dd, baca-balik cocok), HP kembali ke TWRP sendiri (~40 dtk).
- **[observasi]** Tahap A (LBA0-2047, CMD17, 32 hash per 64 sektor): 32/32 hash SAMA dengan backup.
  Tahap B (partisi lk 2 MiB, CMD17): hash gabungan 94af5597 = harapan. Pembacaan 1-2 MiB via loop CMD17 benar.
- **[observasi]** Tahap C (lk via CMD18, 4096 sektor sekali jalan): `ERR at 00008000 code=fffffffe` (-2 = FIFO
  tidak berisi data dalam batas iterasi, respons CMD18 sendiri OK). Tahap D (nvram) tidak jalan. WDT mereset normal.
- **[observasi]** Counter GPT4 (0x10004040+8, kata ke-4 di log "GPT ...") BERJALAN; GPT1-3,6 = 0, GPT5 konstan 0x147.
  Tahap A: 3.492.655 tick/1 MiB; B: 7.589.358 tick/2 MiB. **[dugaan]** GPT4 = 13 MHz -> ~3,6-3,9 MB/s
  untuk CMD17 per sektor (~0,13-0,14 ms/sektor). Frekuensi GPT4 belum terverifikasi.
- **[dugaan]** CMD18 gagal karena parameter (dtyp=2, stop=1 / BLK_NUM besar) atau kondisi kartu; belum didiagnosis.

## 2026-12-25 (M3 langkah 2b: diagnosis CMD18)
- Image `boot_m3c_main.img` (md5 4a2298de...), di-dd + baca-balik cocok, HP kembali ke TWRP sendiri.
- **[observasi]** VAR1 (CMD18, dtyp=2, stop=1, n=8, lk LBA 0x8000): perintah diterima (R1=0x900, tran, ready),
  tetapi FIFO tetap kosong sampai batas iterasi; INT=0 (tanpa DATTMO/DATCRC), SDC_STS=1 (SDCBUSY tertahan),
  BLK_NUM=8. Setelahnya CMD13 R1=0xb00 = kartu di state 5 (data/sending): kartu mulai kirim, controller tidak
  menerima. CMD12 (R1b) gagal (kode 1 = SDC masih sibuk). Controller TERSANGKUT sibuk sehingga VAR2/VAR3 dan
  tahap D (CMD17 nvram) langsung gagal dengan kode 1: hasil mereka TIDAK informatif (efek berantai).
- **[dugaan]** CMD17 jalan (dtyp=1) sementara CMD18 (dtyp=2) tidak: kemungkinan terkait cara controller MTK
  menangani multi-blok (auto-stop/ BLK_NUM / tuning). Belum ditentukan. Prioritas rendah: CMD17 ~3,6 MB/s cukup
  untuk loader (puluhan MB dalam hitungan detik). Jika perlu CMD18: satu varian per boot + reset controller.
- Tahap D (nvram 8 MiB via CMD17) belum terverifikasi; A+B (3 MiB) sudah.
- Catatan: `boot` kini berisi image uji M3c (pass B menyerahkan ke TWRP), bukan boot stok Android.

## 2026-12-25 (M3 langkah 3: loader dari cache TERBUKTI)
- Keputusan user: pakai partisi `cache` (p27, LBA 6701056, 400 MiB) untuk pack awal. Backup mentah p27 (md5
  5a8b9476...) di `backups/cache/` (gitignored). `/cache` di-umount, `pack_test.bin` (4198912 B, md5 621e82e4...)
  di-dd ke awal p27: ext4 cache SENGAJA tertimpa (Android cukup memformat ulang cache). Baca-balik cocok.
- Format pack J2PK (`scripts/mkpack.py`): sektor 0 header + tabel entri, payload mulai di sektor kelipatan 8.
- **[observasi]** `boot_m3d_main.img` (md5 4c254db4...): header terbaca, magic/ver/n benar, hash tabel cocok
  (865759f6). Entri `test` 4.194.427 B dimuat ke 0x60000000 lewat CMD17 (8193 sektor), FNV dari RAM = 4a8e58e3 =
  header. "M3d OK". Waktu muat GPT4 = 13.108.027 tick; **[dugaan]** 13 MHz -> ~1,0 dtk per 4 MiB (~4 MB/s).
- Berikutnya: loader tahap-2 sungguhan = muat payload (kernel XNU + ADT + ramdisk) ke alamat final, turun EL2->EL1,
  lompat. Itu bergantung pada M4 (ADT) dan M5 (patch XNU); sementara bisa menguji turun EL2->EL1 + lompat ke stub A64.

## 2026-12-25 (M3 langkah 4: turun EL2->EL1 + lompat ke kode dari cache TERBUKTI)
- `pack_stub.bin` (18944 B, md5 2111c8fe...) di-dd ke awal p27; `boot_m3e_main.img` (md5 afc06fa9...) ke p14;
  baca-balik cocok; HP kembali ke TWRP sendiri (~40 dtk).
- **[observasi]** Loader di EL2 (CurrentEL=2): HCR_EL2=0x2, SCTLR_EL2=0x30c50830, CPTR_EL2=0x33ff,
  CNTHCTL_EL2=3, ID_AA64PFR0_EL1=0x2222 (EL0-3 semua AArch64+AArch32). Entri `stub` (0x38a8 B) dimuat ke
  0x60000000, FNV cocok (4bad48c9). `ic iallu; eret` ke EL1h.
- **[observasi]** Stub di EL1 jalan: CurrentEL=1, SCTLR_EL1=0x30d00800 (MMU/cache mati), MIDR=0x410fd033
  (Cortex-A53 r0p3), MPIDR=0x80000000, CNTFRQ=0xc65d40 (13 MHz), CPACR_EL1=0x300000, instruksi FP jalan (0x1234),
  `svc #0` ditangkap vektor EL1 (idx 4, ESR=0x56000000, ELR = instruksi sesudah svc) dan kembali dengan benar.
  "M3e STUB OK". **CNTPCT tetap BEKU di EL1** (jadi bukan soal trap EL2; counter memang tidak jalan; GPT4 berjalan).
- M3 (loader tahap-2 dasar) selesai. Berikutnya: M4 (ADT MT6737T, offline) dan M5 (patch xnu-4903; timer XNU
  butuh sumber waktu: CPUXGPT/arch counter harus dinyalakan, atau pakai GPT4).

## 2026-12-25 (M4: ADT MT6737T untuk xnu-4903)
- `scripts/mkadt_j2.py` + `scripts/check_adt_j2.py` + `phase4/M4-DESIGN.md`: ADT 9392 B, semua pemeriksaan terhadap
  lookup xnu-4903.270.47 (cpus, arm-io ranges[1], interrupt-controller master, timer, chosen) lulus.
  RAM XNU = 0x44000000 + 832 MiB. Analisis source xnu lewat `gh api` (tidak diunduh ke repo).
- Izin user: unduh `DeviceTree.n51ap.im4p` (103.685 B) dari IPSW 12.5.8 via range request. Tidak terenkripsi;
  /product lengkap dipakai. Tak ada tulis ke HP pada M4.
- Berikutnya: loader isi boot_args (rev 2) + muat kernel/ADT; M5 patch xnu-4903 (AIC->GICv2, timer, A53).

## 2026-12-25 (M5a: xnu-4903.270.47 BCM2837 DIBANGUN di CI)
- Repo di-push ke `svega-labs/ios-j2prime` (private) atas izin user. Workflow `.github/workflows/xnu4903.yml` +
  `ci/xnu4903/build.sh` (+ `ci/xnu4903/patches/`), runner `macos-15` (macos-14 tidak didukung, macos-13 antre >9 mnt).
- **[observasi]** Run 51769767984 (macos-15, Xcode 16, SDK 15.0, KERNEL_CONFIG=RELEASE, MACHINE_CONFIG=BCM2837):
  menghasilkan `kernel.release.bcm2837.unstripped` = **Mach-O 64-bit arm64 executable** (8,1 MB; xnu-4903.270.47
  dikompilasi untuk Cortex-A53/Raspberry Pi 3 tanpa patch HP). Entry (LC_UNIXTHREAD) pc=0xfffffff007098098,
  __TEXT 0xfffffff007004000, __TEXT_EXEC 0xfffffff007094000, `_arm_init` 0xfffffff00719c79c.
- Perbaikan yang dibutuhkan (semua di ci/xnu4903): `ARCH_STRING_FOR_CURRENT_MACHINE_CONFIG=arm64` (xnu memanggil
  alat internal embedded_device_map), `WERROR=` (clang baru), `RELEASE` (CTF mati untuk ARM; ctf* tak ada di Xcode),
  patch `CORE_NCTRS`, `assym.s` via awk (clang baru mencetak `.byte N` untuk nilai 1 karakter dan label/direktif
  di baris terpisah), header firehose dari libdispatch + `#if OS_FIREHOSE_SPI`->`#if 1`, `MT_CORE_NFIXED` bawaan,
  `makekdebugevents.py` Python 2 -> 3, `availability.pl` dari AvailabilityVersions, header libplatform.
- `libfirehose_kernel` asli GAGAL dikompilasi (libdispatch 2018 vs Xcode 16); diganti stub otomatis dari simbol
  Undefined (os_log kernel mati; 24 simbol termasuk `_Block_*`, `_NSConcrete*Block`). Sisa galat make = salinan
  lldbmacros ke dSYM saja. Artefak lokal: `kernel-src/built/bcm2837.unstripped` (gitignored).
- Berikutnya: board config `MT6737T` (salin pola BCM2837), loader memuat Mach-O ini (segmen dari load command), uji QEMU.

## 2026-12-25 (M5b: xnu-4903 MT6737T DIBANGUN di CI)
- Patch `ci/xnu4903/patches/0100-mt6737t-board.patch` (10 berkas): `MASTER.arm64.mt6737t`, `MakeInc.def`,
  `board_config.h` + `MT6737T.h` (`CORE_NCTRS 6`), `proc_reg.h`/`machine_routines.c` (MT6737T = Cortex-A53 seperti
  BCM2837), `pe_identify_machine.c` (tbd_ops "mt6737t-io", GICv2 init: GICD +0x1000, GICC +0x2000 dari gPicBase),
  `sleh.c` (`sleh_irq` baca GICC_IAR, PPI 27/30 -> `rtclock_intr`, lainnya di-mask, EOI), `pe_serial.c`
  (konsol = zona console ramoops 0x43fce000, header 'DBGC'). Diterapkan bersih ke source asli.
- **[observasi]** Run 51776197175 (MACHINE_CONFIG=MT6737T, RELEASE): sukses; `kernel.release.mt6737t.unstripped`
  Mach-O arm64 (8,1 MB; lokal `kernel-src/built/mt6737t.unstripped`, sha256 5454a78c...), entry/segmen sama dengan
  build BCM2837. Disassembly `sleh_irq` membuktikan jalur GIC masuk (`and w9,w20,#0x3ff; cmp #30; ccmp #27; bl
  _rtclock_intr`), sedangkan build BCM2837 memakai `blr` ke interrupt_handler. String "mt6737t-io" ada di kernel.
  Simbol gic_* tidak terlihat karena LTO meng-inline.
- BELUM DIJALANKAN di HP. Menunggu: (1) HP kembali ke TWRP; (2) percobaan CPUXGPT (fakekern, pack 34.304 B, dibangun):
  nyalakan counter arch timer lewat SMC ATF 0x82000201 (INDEX 0x10200674, CTL 0x10200670, CLK_DIV1|EN) dan lihat
  apakah CNTPCT berjalan; (3) loader yang memuat Mach-O dari load command.

## 2026-12-25 (M3h di HP: loader Mach-O + CPUXGPT TERBUKTI; kernel MT6737T diam)
- Ditulis (izin user "eksekusi", HP di TWRP): `pack_h.bin` (8.128.000 B, md5 7de50231...) ke awal p27 dan
  `boot_m3h_main.img` (md5 2b8f1091...) ke p14, baca-balik cocok, `adb reboot`; HP kembali ke TWRP sendiri (WDT).
- **[observasi]** Loader: kmeta OK (text_va 0xfffffff007004000, entry_va ...098098, extent 0x830000, 8 segmen); 8 segmen +
  ADT dimuat dari eMMC ke RAM dan hash FNV semuanya cocok; ADT PA 0x44834000, boot_args 0x44838000, topOfKernelData
  0x4483c000, entry PA 0x44098098; lompat ke kernel dari EL1 dengan x0=boot_args.
- **[observasi] CPUXGPT: `CNTPCT` BEKU -> BERJALAN setelah SMC ATF** (0x82000201: INDEX 0x10200674 <- 0; CTL 0x10200670 <-
  (ctl & ~0x700) | 0x100 | 1; CTL awal 0x0, sesudah 0x101). CNTFRQ 0xc65d40 (13 MHz). Masalah counter beku SELESAI.
- **[observasi]** Setelah lompat ke kernel: TIDAK ada keluaran apa pun di ramoops (kernel tidak mencapai serial_init/kprintf),
  lalu WDT 28 dtk mereset ke TWRP. Belum diketahui: kernel hang di start.s/arm_vm_init, atau exception (tanpa konsol).
  **[dugaan]** gagal sebelum konsol ramoops hidup (boot paling awal, MMU-off/transisi MMU).
- Berikutnya: observasi awal boot. Opsi: (a) QEMU virt cortex-a53 (butuh `qemu-system-arm` + `gdb-multiarch`, belum terpasang;
  alamat RAM sama dengan HP: 0x40000000) memakai pack/ADT yang sama; (b) breadcrumb di start.s (MMU-off) ke ramoops/layar.

## 2026-12-25 (sesi 3: QEMU harness; penyebab "diam" ditemukan = instruksi LSE)
- User memasang `qemu-system-arm` (QEMU 6.2) dan `gdb-multiarch`. Ditulis `scripts/qemu-j2.py` (QEMU `virt`, RAM 0x40000000 1 GiB,
  segmen Mach-O + ADT + boot_args di PA yang sama dengan loader M3h, stub EL1: cpacr/sctlr/sp=0x45000000/x0=boot_args/br entry;
  keluaran: `qemu.log` (-d int), `regs.txt`, `console.txt` dari zona ramoops 0x43fce000, `fb.png`; `--gdb` = `-s -S`, `--cpu max`)
  dan `scripts/kdis.py` (simbolkan + disassemble alamat VA Mach-O dengan aarch64-linux-gnu-objdump). gdb-multiarch terbukti:
  tbreak di entry PA 0x44098098 -> x0=0x44838000 (boot_args), sp=0x45000000.
- **[observasi]** `-cpu cortex-a53`: kernel MT6737T berjalan melewati MMU (VA 0xfffffff007...), vektor terpasang, lalu
  **Undefined Instruction** (ESR 0x0) di `_lck_mtx_init_ext+0xa4` = `ldadd w9,w8,[x8]`; juga `casal` di `_handle_debugger_trap`,
  `ldclrl` dst. Itu **LSE atomics (ARMv8.1)** yang TIDAK ada di Cortex-A53: clang macOS (Xcode 16) default arm64 = apple-m1.
  Kemudian cascade: panic path memakai LSE juga -> exception berantai, konsol tak sempat menulis. **Penjelasan "tidak ada keluaran" di HP.**
  Bukti kompilator: `clang -target arm64-apple-macos12 -O2` -> `ldaddal`; dengan `-mcpu=cortex-a53` -> `ldaxr/stlxr`.
- **Perbaikan**: `MACHINE_FLAGS_ARM64_MT6737T = -DARM64_BOARD_CONFIG_MT6737T -mcpu=cortex-a53` (di `0100-mt6737t-board.patch`).
- **[observasi]** `-cpu max` (punya LSE): kernel yang SAMA jalan jauh: konsol ramoops hidup, kernel_bootstrap, IOKit start, lalu
  `panic: Unable to find driver for this platform: "N51AP"` (IOPanicPlatform; xnu publik tak punya AppleARMPE). Panic log lengkap
  (versi kernel, boot-args, backtrace) tertulis. Di sini ADT, boot_args, MMU, konsol, timer di QEMU terbukti benar.
- Berikutnya: CI build ulang MT6737T dengan -mcpu=cortex-a53 -> uji di QEMU `cortex-a53` (harus sampai panic yang sama) -> baru HP.
  Setelah itu: platform expert minimal (subclass IODTPlatformExpert + personality di `iokit/KernelConfigTables.cpp`, skor > 0).
- **[observasi]** CI run 51780231199 (MT6737T, `-mcpu=cortex-a53`): sukses; `kernel-src/built/mt6737t_a53.unstripped`
  (sha256 2e710ffe...). Di QEMU `-cpu cortex-a53` kernel ini TANPA LSE sampai panic yang sama dengan `-cpu max`
  ("Unable to find driver for this platform: N51AP"); satu-satunya exception = `udf` sengaja di jalur panic. Konsol ramoops terisi.
- `scripts/build_m3h.sh kernel-src/built/mt6737t_a53.unstripped` -> `pack_h.bin` 8.476.160 B (md5 8ef58a31..., sha256 6121ace1...,
  extent 0x888000, verifikasi host OK). Image `boot_m3h_main.img` TIDAK berubah (md5 2b8f1091, sudah di HP). BELUM ditulis ke HP:
  menunggu izin user (cache p27 saja).

## 2026-12-25 (sesi 3: KERNEL xnu-4903 HIDUP DI HP)
- Izin user "Ya, tulis & reboot". Ditulis: `pack_h.bin` (8.476.160 B, md5 8ef58a31..., sha256 6121ace1...) ke awal `cache` p27 (/cache
  di-umount, readlink -> mmcblk0p27), baca-balik md5 cocok; `adb reboot`; HP kembali ke TWRP sendiri.
- **[observasi]** last_kmsg: loader M3h memuat 8 segmen + ADT (semua hash cocok), CNTPCT BEKU -> BERJALAN, lompat ke entry PA 0x44098098,
  lalu **konsol ramoops kernel terisi**: `panic: Unable to find driver for this platform: "N51AP"`, Boot args, Kernel version
  ...RELEASE_ARM64_MT6737T. HASIL IDENTIK dengan QEMU cortex-a53. Penyebab "diam" (LSE) terbukti benar dan sudah diperbaiki.
- Berikutnya (M5c): platform expert minimal (subclass IODTPlatformExpert + personality di iokit/KernelConfigTables.cpp, skor > 0),
  build CI, uji QEMU dulu lalu HP. Lalu root device / launchd (M6).

## 2026-12-25 (sesi 3: platform expert J2PlatformExpert jalan di QEMU dan HP)
- Patch `0200-j2-platform-expert.patch` (subclass IODTPlatformExpert, personality IONameMatch=N51AP skor 1000 di KernelConfigTables.cpp)
  + MT6737T tanpa `no_printf_str/no_kprintf_str` (RELEASE membuang string kprintf). CI run 51783053676 sukses
  (`kernel-src/built/mt6737t_pe.unstripped`).
- **[observasi]** QEMU cortex-a53: tidak ada panic, 0 exception; konsol: kprintf initialized, GIC/timer ditemukan di ADT, scheduler,
  `J2PlatformExpert::start provider=N51AP` + `start OK`; lalu diam (70 dtk). **[dugaan]** QEMU tak mengirim tick: GIC virt beda alamat
  dari HP, jadi timer tidak pernah menembak dan penantian (IORTC 30 dtk) tak berakhir. QEMU tak bisa menguji lebih jauh dari titik ini.
- Riset sub agent: `phase4/M6-DESIGN.md` (xnu publik TANPA bsd/hfs & IOStorageFamily; rekomendasi: ramdisk `rd=md0` + mockfs dulu,
  lalu port HFS, lalu driver MSDC; IORTC dibutuhkan agar IOKitInitializeTime tidak menunggu 30 dtk).
- Izin user "Ya, tulis & reboot": `pack_pe.bin` (8.693.248 B, md5 a55a3be0..., sha256 999b3998...) ke awal cache p27, baca-balik cocok
  (catatan: count harus ceil(N/4096)=2123, pembacaan pertama dengan 2122 salah hitung), reboot, TWRP kembali sendiri.
- **[observasi]** last_kmsg HP IDENTIK dengan QEMU sampai `J2PlatformExpert: start OK`. Setelah itu tak ada log (WDT 28 dtk
  memotong sebelum penantian IORTC 30 dtk habis; tidak diketahui apakah timer/GIC HP menembak). Tidak ada panic.
- CI run 51785571870: menambah `publishResource("IORTC")` di J2PlatformExpert. Berikutnya: uji QEMU, tulis ke HP (izin), lihat log lanjut.

## 2026-12-25 (akhir sesi 3: berhenti, kuota GitHub Actions habis)
- Temuan sesi: LSE (0100), platform expert (0200), GIC offset/printf->ramoops (0300), PPI 30 (0400), log boot (0500), penanda kb: (0600).
  Bug 0500: makro log mengaktifkan `bsd_init_kprintf` -> titik koma hilang di `sysctl_mib_init()` (diperbaiki).
- QEMU (kernel run 51799127544): macet antara kembalinya `PE_init_iokit` dan `read_random`; sistem hidup (15 IRQ/60 dtk).
- Run 51801957088 (patch 0600) DIBATALKAN (kuota). HANDOFF.md bagian 6-7 diperbarui. HP di TWRP, `cache` = pack_rtc.bin.
- Workflow kini juga mengunggah artefak kecil `kernel-<mesin>`.

## 2026-12-26 (sesi 4: akar masalah macet ditemukan)
- gdb di QEMU: thread utama tidur di `ml_get_max_cpus` (event `&max_cpus_initialized`) karena `ml_init_max_cpus` tak pernah dipanggil -> patch 0700.
- Dengan poke gdb boot lanjut sampai `kb: before read_random`, lalu data abort di `lck_mtx_lock(NULL)` (prng.lock.mutex) -> patch 0800 (PRNG sementara).
- Belum dibangun di CI; hasil uji akan dicatat di HANDOFF bagian 6.
- CI 51825491668 (0700+0800) sukses; QEMU: bsd_init sampai mbinit, macet di waitForSystemMapper -> patch 0900.
- CI 51827512833 gagal kompilasi (setMapperRequired protected). Akar sebenarnya: makro `super`=IOService -> IOPlatformExpert::start tak jalan. Patch 0900-j2-real-super-start.\n- CI 51833813974 (0900): IOPlatformExpert::start jalan; panic read_random di IOPMrootDomain::start -> patch 1000 (PRNG didaftarkan sebelum PE_init_iokit).
- CI 51835814426 (1000): bsd_init sampai pipeinit/psem; panic pthread_functions NULL -> patch 1100 (stub).
- CI 51837716561 (1100): sampai socketinit/domaininit; panic g_crypto_funcs NULL di tcp_init (AES). Perlu keputusan: corecrypto asli vs shim minimal.

## 2026-12-26 (sesi 5: dari root HFS ke launchd asli di QEMU)
- Driver virtio-blk (patch 1700; CI 51895888419): `rd=vd0` mount HFS dari disk virtio tanpa ramdisk, init uji exit 42.
- `scripts/mkhfsx_j2.py`: image HFSX buatan sendiri (tanpa mount/sudo; validasi `7zz`). IPSW iPhone6,1 12.5.8 diunduh (izin user), root DMG = APFS; `7zz` 23.01 membaca; decmpfs dipulihkan `scripts/decmpfs_j2.py`.
- launchd asli: panic `thread_selfid` NULL -> libpthread-330.250.2 kern/ dibangun ke kernel (patch 1800, 8 putaran CI: guard header bentrok, struct ksyn_waitq_element, qos headers, cabang arm64 ditulis sendiri, vm_fault tag, panic/pthread_kern/current_uthread ganda).
- dyld: `amfi_check_dyld_policy_self() failed` -> `__mac_syscall("AMFI",90)` dijawab kernel (patch 1900). Nama policy diamati lewat gdb.
- "No service cache" -> tambah xpcd_cache.dylib. `exit(0)` -> thread workqueue tak terbuat karena mach_vm_map/allocate STUB -> `*_kernel` (CI 51913937600: banner launchd tampil).
- Gerbang launchd: `fsck: required boot task not present` (root diperluas), `boot task is not a platform binary` (2000), `failed to get the code signing identity` (2100 tak cukup; akar: CS_SIGNED tak pernah menyala -> 2200).
- CI 51926868225: launchd lolos, `fsck` (pid 2) macet di `sysctlbyname`; `j2_systrace` (2300): hanya 201 syscall seluruh boot; gdb attach: SLIST sysctl self-loop pada `kern.pthread_mutex_default_policy` (terdaftar ganda) -> perbaikan di 1800 (CI 51935301199, belum diuji).
- Sub-agent: review arm64 libpthread/AMFI (cocok; risiko PTHREAD_T_OFFSET) dan draf driver eMMC baca-saja (`draft_emmc/`, belum terhubung). Temuan: jalur HP terbukti = TWRP dd/Heimdall, bukan fastboot boot.
- Repo dijadikan PUBLIK oleh user (menit Actions gratis). Audit: tak ada biner/identitas terlacak.
- Dokumen baru: `ci/xnu4903/PATCHES.md`, `ROOTFS.md`, `scripts/gdb/README.md`. Sesi ditutup atas permintaan user; tanpa `git push`.

## 2026-12-27 (kembali ke boot stok)
- **[observasi]** `heimdall flash --boot bahan/stock-boot-recovery/boot.img --no-reboot` (sha256 3bd3e881...853a cocok) -> "boot upload successful" 100%. Boot Android belum diverifikasi.

## 2026-12-27 (uji HP #1: kernel mt6737t_se)
- **Hasil uji HP #1 kernel `mt6737t_se` (2026-12-27 sore) [observasi]:** HP di Download Mode -> `heimdall flash --boot bahan/twrp/extracted/recovery.img --no-reboot` (sha256 df6db460...1b0 cocok; berhasil percobaan 1) -> TWRP 3.6.1 muncul di `boot` tanpa tombol (Vol Up lemah; recovery stok di partisi recovery tak bisa dipakai; by-name: boot->p14, cache->p27, recovery->p13, userdata->p29). Dari TWRP (adb root): `pack_h.bin` (79de25b3...) -> cache p27 dan `boot_m3h_main.img` (2b8f1091...) -> boot p14, baca-balik MD5 COCOK (catatan: count baca-balik boot = ceil(14839824/4096) = 3624, bukan 3623), `adb reboot`, kembali ke TWRP ~70 dtk. `last_kmsg` (6565 B, disimpan di `~/hp-logs/last_kmsg_pass1.bin`, di luar git): loader M3h memuat 8 segmen + ADT (hash cocok) -> EL1 -> **kernel xnu-4903 (build 2026-12-27 08:06 UTC) berjalan di HP sampai `bsd_init` selesai dan berhenti di `Waiting on IOMedia Apple_HFS`** (menunggu perangkat root; HP belum punya driver eMMC di kernel) lalu WDT 28 dtk mereset. GIC asli: `gicd_off=0x1000 gicc_off=0x2000`; `CNTPCT` BEKU -> BERJALAN setelah SMC XGPT; kernel_bootstrap/sched/IOKit/`J2PlatformExpert: start OK`/vfs `hfs: registered (built-in)` semua lewat. BELUM terbukti: tick timer (interupsi) di HP - kernel hanya diam menunggu root, dan WDT mereset sebelum ada pesan 'masih menunggu'.
- **Langkah berikut utk HP:** (1) heartbeat/tick bukti timer asli (mis. thread kernel yg `printf` tiap 2 dtk, atau panjangkan WDT); (2) driver eMMC (MSDC0 0x11230000) sebagai block device `vd0`-style (draf `ci/xnu4903/files/draft_emmc/j2_emmc.c`; CMD17 PIO terbukti, CMD18 tersangkut), root HFSX dari `userdata` p29 (butuh konfirmasi eksplisit user), lalu launchd di HP. Status HP sekarang: boot=loader M3h (TWRP tertanam, serah-terima setelah WDT), cache=pack kernel baru; Android TIDAK boot (kembalikan dgn `heimdall flash --boot bahan/stock-boot-recovery/boot.img --no-reboot`).

## 2026-12-27 malam (uji HP #2: tick timer)
- **HASIL UJI HP #2 — TICK TIMER TERBUKTI DI HP ASLI (2026-12-27 malam; kernel `mt6737t_hb` = CI 52092505071, patch 3300; pack md5 83302118...) [observasi]:** `last_kmsg_pass2.bin` (7137 B, `~/hp-logs/`): `j2hb[0] t=321 ms`, `[1] t=2322`, ... `[27] t=54349 ms` = 28 baris, selang TEPAT 2001 ms (thread kernel dibangunkan interupsi timer via `assert_wait_timeout`) => GIC + timer fisik (CNTP/PPI 30) + CNTFRQ 13 MHz BEKERJA di J2 Prime; patch 0400 benar. WDT mereset pada ~55 dtk sejak awal kernel (setelah baris ke-27), bukan 28 dtk (loader memperpanjang). QEMU dgn `root-full31.img` (pangkas) + kernel yg sama: tanpa panic, 90 baris j2hb, hanya SpringBoard SIGABRT.
- **LANGKAH BERIKUT (diminta user): driver eMMC.** Rencana ringkas: patch 3400 = integrasi `j2_emmc.c` (draf) spt patch 1700 (vblk) + kick WDT dari thread heartbeat (boot-arg `j2_wdt=1`, default MATI krn QEMU tak punya RGU 0x10212000 -> data abort); uji 1 = `j2_emmc_selftest` baca LBA 0-15 (FNV harus = `phase4/m3/expected_lba0_15.txt`); uji 2 = mount HFS root dari eMMC (root harus ditulis ke userdata p29 -> konfirmasi eksplisit user).

## 2026-12-27 malam (uji HP #3: driver eMMC)
- **HASIL UJI HP #3 — DRIVER eMMC BEKERJA DI HP ASLI (2026-12-27 malam; kernel `mt6737t_emmc` = CI 52097539189, patch 3400; cmdline loader `j2_emmc=1 j2_emmc_off=6701056 j2_emmc_len=64 j2_emmc_selftest=64`; pack md5 b8a86d86..., loader md5 950b701b...) [observasi]:** `last_kmsg_pass3.bin`: `MSDC_CFG=0x2000299 IOCON=0 PS=0x81ff0002 SDC_CFG=0x4020000 SDC_STS=0` (= keadaan warisan LK), `CMD13 err=0 R1=0x900 state=4`, 64 sektor LBA 6701056..6701119 (cache p27) dibaca `err=0`, dan **ke-64 hash FNV COCOK dgn 64 sektor pertama `pack_h.bin`** (referensi dihitung di host) -> baca CMD17 PIO dari kernel XNU benar di LBA tinggi; `vd0 siap (BACA-SAJA)`. Percobaan pertama, tanpa galat. j2hb tetap 28 baris sampai ~54,4 dtk lalu WDT.
- **Peta partisi (sysfs TWRP) [observasi]:** boot p14 start 212992 size 32768 sektor; system p26 start 393216 size 6307840; cache p27 start 6701056 size 819200; **userdata p29 start 7643136 size 7618560 sektor (3720 MiB)**; eMMC 15269888 sektor. by-name: boot->p14, cache->p27, recovery->p13, userdata->p29.
- **LANGKAH BERIKUT:** root dari eMMC = tulis `root-full31*.img` (3575 MiB, 7321592 sektor) ke userdata p29 (butuh konfirmasi eksplisit user), cmdline `rd=vd0 j2_emmc_off=7643136 j2_emmc_len=7321592 j2_wdt=<detik>`; root pertama harus fstab `rw,noauto` (driver baca-saja; mount rw akan EROFS).

## 2026-12-27 malam (root ke userdata, uji HP #4)
- **ROOT DI userdata p29 TERTULIS & TERBUKTI (2026-12-27 malam; izin eksplisit user) [observasi]:** `root-full31ro.img` (3.748.655.104 B, 915199 blok, 7321592 sektor; sha256 `918377cba2b95e3b610c9cd92b621ef628c40c52e438b4a3a32483f829867bb0`; fstab `rw,noauto`, dibuat dari `stage4`) -> `/dev/block/mmcblk0p29`; baca-balik penuh sha256 di HP COCOK. PELAJARAN: (1) `adb exec-in dd` ke blok = ~1 MB/s (blok pendek dari soket) -> pakai potongan 512 MiB `adb push`->/tmp HP (tmpfs 704 MB), cek MD5, `dd`; (2) **busybox dd TWRP 32-bit (`armv7l`) gagal `Invalid argument` pd `seek` >= 2 GiB** (3 potongan terakhir gagal diam-diam krn skrip hanya `tail -1` tanpa cek kode keluar -> baca-balik pertama BEDA dbfb9d25...); solusi: `losetup -o <offset64> /dev/block/loop0 /dev/block/mmcblk0p29` lalu `dd` ke loop0 (uji: ukuran loop = sisa partisi tepat); (3) selalu cek kode keluar dan `echo 3 > /proc/sys/vm/drop_caches` sebelum baca-balik. Skrip: `/tmp/j2-write-root*.sh` (di luar repo).
- **UJI HP #4 (root dari eMMC) dimulai:** cmdline loader/pack: `-v debug=0x14e cpus=1 serial=0 rd=vd0 j2_emmc=1 j2_emmc_off=7643136 j2_emmc_len=7321592 j2_wdt=900 j2_exectrace=1 j2_exittrace=1`; pack md5 1917b69c..., loader md5 ca722990... (ditulis ke cache p27 / boot p14, baca-balik cocok). WDT dikick 900 dtk lalu berhenti -> HP reset ke TWRP; selama itu `adb` tak ada. Loader selftest lama: `~/hp-logs/boot_m3h_selftest_950b701b.img`.

## 2026-12-27 malam (HASIL uji HP #4)
- **HASIL UJI HP #4 — iOS 12.5.8 USERLAND BOOT DI J2 PRIME ASLI DARI eMMC (2026-12-27 malam; kernel `mt6737t_emmc`, pack md5 1917b69c..., loader md5 ca722990...) [observasi]:** `last_kmsg_pass4.bin` (38 KB, `~/hp-logs/`): `j2_emmc: ... CMD13 state=4`, `vd0 siap (BACA-SAJA), jendela 7643136..14964727 (3574 MiB)`, `BSD root: vd0`, **`hfs: mounted j2root on device b(1, 0)`**, `load_init_program: attempting to load /sbin/launchd`, banner `Darwin Bootstrapper 6.0.0 ... launchd`, boot-args terbaca, `Early boot complete. Continuing system boot.`, **60 label xpcproxy unik ter-spawn, pid sampai 74** (backboardd, SpringBoard, CommCenter, sharingd, navd, ...), 0 galat baca eMMC, TANPA panic; heartbeat `j2hb[450] t=902489 ms` lalu WDT (kick 900 dtk berhenti -> HP reset ke TWRP seperti dirancang). Kegagalan hanya karena root BACA-SAJA: `tzinit: create_symlink ... Read-only file system` -> abort (xstat 0x6), `Could not bind to system logger socket: Read-only file system`, **logd SIGTRAP** (kemungkinan tak bisa membuat berkas di /var).
- **TEMUAN WAKTU [observasi+inferensi]:** `t=902 s` kernel tetapi HP kembali ke TWRP hanya ~516 dtk setelah `adb reboot` (selisih overhead loader+TWRP ~42 dtk dari uji #2) => counter berdetak ~**2x lebih cepat** dari CNTFRQ yg dilaporkan (13 MHz); konsisten dgn WDT '28 dtk' yg di kernel terlihat 55 dtk (uji #2) dan `j2_wdt=900` hanya ~450 dtk nyata. Dugaan: frekuensi sebenarnya 26 MHz -> jam kalender iOS berjalan 2x cepat; perbaikan: `timebase-frequency` 26 MHz di ADT (`scripts/mkadt_j2.py`) atau tulis CNTFRQ. BELUM diverifikasi langsung.
- **LANGKAH BERIKUT:** (1) tulis eMMC (CMD24/CMD25 PIO) di `j2_emmc.c` terbatas pada jendela -> `mount -uw /`, fstab `rw`, root rw (butuh image fstab `rw` atau remount); (2) perbaiki timebase 26 MHz; (3) lihat SpringBoard/backboardd di HP; (4) layar (framebuffer FB 0x7fafe000 540x960 ARGB8888 pitch 2160 dari ADT).

## 2026-12-27 malam (uji HP #5: tulis eMMC)
- **HASIL UJI HP #5 — TULIS eMMC + ROOT RW BEKERJA DI HP ASLI (2026-12-27 malam; kernel `mt6737t_emmcw` = CI 52109257891; pack md5 ad2b79e5..., loader md5 46dc4a35...; cmdline `rd=vd0 j2_emmc=1 j2_emmc_off=7643136 j2_emmc_len=7321592 j2_emmc_rw=1 j2_emmc_wtest=1 j2_rootrw=1 j2_wdt=420 j2_exectrace=1 j2_exittrace=1`; timebase ADT 26 MHz) [observasi]:** `last_kmsg_pass5.bin` (22,8 KB): `PENULISAN DIIZINKAN di jendela`, `tulis LBA 7643136 ok`, **`wtest ... baca=0 tulis=0 baca2=0 sama=1`** (offset TX FIFO 0x18 + bit tulis CMD24 + urutan TXCNT/XFER/CMD13 BENAR di percobaan pertama), `vd0 siap (BACA+TULIS)`, `j2: root dipasang rw`, `hfs: mounted j2root`, tulis LBA 7643496.. dst 'ok' tiap sektor (baca-balik cocok), **0 galat tulis/verifikasi**. **`tzinit` kini SUKSES (xstat 0x0; symlink timezone tertulis), `logd` tak lagi crash.** 84 label xpcproxy unik, pid sampai 96. Exit non-0 tersisa: **SpringBoard SIGABRT** (tak ada display), **CommCenter SIGSEGV (0xb)** (telephony/baseband), **analyticsd SIGABRT**, DumpPanic exit 1, sysstatuscheck exit 1 (lama). **Timebase 26 MHz TERVERIFIKASI:** `j2hb[210] t=443293 ms` dan HP kembali ke TWRP 505 dtk setelah reboot (WDT dikick 420 dtk nyata + loader/TWRP ~60-80 dtk); sebelumnya t=902 s vs ~450 s nyata. (Jam iOS kini benar.)
- **KEHATI-HATIAN:** root `rw` + reset WDT = tak ada unmount bersih (HFSX tanpa jurnal) -> volume bisa kotor; boot berikutnya perlu dipantau (fsck/'volume was not cleanly unmounted'); image emas ada di laptop (`~/ipsw-j2-iphone6-1/root-full31ro.img`, sha256 918377cb...) utk tulis ulang ke userdata (~20 mnt).
- **LANGKAH BERIKUT:** layar. xnu sudah menginisialisasi video console dari FB loader (`initialize_screen: b=7FAFE000 w=0x21C h=0x3C0 r=0x870`) -> kemungkinan log `-v` tampil di layar; SpringBoard/backboardd butuh IOMobileFramebuffer + IOSurface (lihat `../NOTES.md` proyek sweet, patch 0046 'built-in IOSurface + IOMobileFramebuffer', rencana render CPU).

## 2026-12-27 malam (HOLD flash HP)
- **!!! HOLD (perintah user 2026-12-27 malam): JANGAN menulis/flash ke HP (boot/cache/userdata, heimdall, adb reboot ke uji) sampai user bilang lanjut.** Hanya user yang bisa mencabutnya. Boleh: CI, QEMU, membangun pack/loader di host (TANPA menulis), RE, dokumentasi. Uji layar `j2_fbtest=1` (patch 3500, CI 52123646059) MENUNGGU: user harus MELIHAT layar saat uji (urutan warna merah, hijau, biru, putih, hitam tiap 3 dtk lalu 8 batang warna). HP terakhir: TWRP aktif, boot=loader uji #5 (cmdline tulis eMMC+root rw), cache=pack uji #5, userdata=root (rw, mungkin kotor), Android tak bisa boot.

## 2026-12-27 malam (volume kotor, iotrace, fbtest siap)
- **!!! TEMUAN PENTING (QEMU, 2026-12-27 malam): VOLUME HFS KOTOR SETELAH RESET MENDADAK [observasi].** HFSX kita TANPA JURNAL. Root rw yg dihentikan mendadak (QEMU dibunuh = setara WDT) -> boot berikutnya: (a) dgn `j2_rootrw=1` (mount rw awal) kernel MENOLAK: `hfs_mounthfsplus: cannot mount dirty non-journaled volumes` -> EINVAL berulang, tak ada panic, 0 proses (sumber: `bsd/hfs/core/hfs_vfsutils.c` baris ~420; hanya utk mount rw AWAL); (b) tanpa `j2_rootrw` kernel mount **ro** (boleh utk volume kotor), launchd `fsck -q` exit 0 TANPA memperbaiki, lalu `mount -uw` (fstab `rw`) berhasil tetapi HFS mencatat korupsi nyata: `BlockMarkFreeInternal() trying to free unallocated blocks`, `hfs_mark_inconsistent: Runtime corruption detected ... fsck will be forced on next mount`, `Removed 1 orphaned files` (bitmap alokasi tak ikut tertulis; buffer cache tak di-flush). **KONSEKUENSI HP: `userdata` p29 SEKARANG KOTOR** (uji #5 rw lalu reset WDT). Uji HP berikut dgn `j2_rootrw=1` akan GAGAL mount; gunakan root RO (`j2_rootrw` dihapus; cmdline fbtest di `~/hp-ready/fbtest` sudah ro) ATAU tulis ulang golden `root-full31ro.img` ke userdata. **Perbaikan permanen:** patch 3700: `j2_halt=<detik>` = `reboot_kernel(RB_AUTOBOOT)` (matikan proses, sync, vfs_unmountall -> volume bersih) SEBELUM kick WDT berhenti (pakai `j2_halt` < `j2_wdt`, mis. wdt-60); `j2_hfsdirty=1` = izinkan mount rw volume kotor (diagnostik saja). Opsi lebih kuat (belum): jurnal HFS di `mkhfsx_j2.py`.
- **Jejak IOKit (patch 3600) [observasi QEMU]:** 29 dari 30 pencarian layanan unik `n=0`: `IOMobileFramebuffer`, `AppleM2ScalerCSCDriver`, `AppleARMBacklight`, `IOAcceleratorES` (GPU), `AppleMultitouchSPI/Device`, `AppleKeyStore`, `IOPMPowerSource`, `AppleHDQGasGaugeControl`, `IOAESAccelerator`, `AppleBaseband`, `BSD Name=disk0`, dll (daftar lengkap di `DISPLAY-DESIGN.md` bagian 6).
- **Siap-tulis (TAHAN, HOLD):** `~/hp-ready/fbtest/{boot_m3h_main.img (md5 c1ba2f7d...), pack_h.bin (md5 96beb4b3...)}` = kernel CI 52124024511 + cmdline `... rd=vd0 j2_emmc=1 j2_emmc_off=7643136 j2_emmc_len=7321592 j2_fbtest=1 j2_wdt=150 j2_exittrace=1` (root RO, aman utk volume kotor). Alur uji: tulis pack->cache p27, loader->boot p14 (via TWRP), reboot; USER HARUS MELIHAT LAYAR ~25 dtk pertama (warna merah, hijau, biru, putih, hitam tiap 3 dtk lalu 8 batang).

## 2026-12-27 malam (jurnal HFS)
- **JURNAL HFS TERBUKTI DI QEMU (solusi volume kotor) [observasi 2026-12-27 malam]:** `mkhfsx_j2.py --journal-mb N` membuat volume berjurnal (attr `0x2100`, `lastMountedVersion` 'HFSJ', `journalInfoBlock` di VH, berkas root `.journal_info_block` (1 blok) + `.journal` (N MiB), JIB flags `InFS|NeedInit`=5). Mount pertama: `hfs: Initializing the journal (joffset ... sz 0x800000)` (kernel membuat header sendiri; flag NeedInit terhapus). Run rw lalu dibunuh mendadak (VH: journaled=True, unmounted=False) -> boot berikut dgn `j2_rootrw=1`: **`jnl: replay_journal: from ... to ... journal replay done`, `hfs: Removed 1 orphaned / unlinked files`, mounted rw, TANPA 'cannot mount dirty' dan TANPA 'BlockMarkFreeInternal'.** Jadi reset WDT/panic/baterai dicabut tak lagi mengotori volume. Peringatan kosmetik `jnl: ... flushing fs disk buffer returned 0x19` = `DKIOCSYNCHRONIZE` (ioctl jurnal, `_IOW('d',22,dk_synchronize_t)`) tak ditangani driver; ditambahkan `case DKIOCSYNCHRONIZE` di `j2_vblk.c` dan `j2_emmc.c` (belum di-build). Slack 96 MiB habis dlm 4 mnt krn **`/private/var/vm/swapfile0` 64 MiB** (dynamic pager) -> golden baru slack 220 MiB.
- **GOLDEN v2 (siap, BELUM ditulis ke HP):** `~/ipsw-j2-iphone6-1/root-v2j.img` = stage5 (stage4 + berkas jurnal) `--slack-mb 220 --journal-mb 8`: 3707,0 MiB = **7591968 sektor** (muat di userdata p29 = 7618560 sektor, sisa 13 MiB), 56322 blok bebas, sha256 `f5710dd99d7b66a2f8fdc5a4046ee0f7216310702f8802fa101385a663339d6e`. cmdline utk root ini: `j2_emmc_len=7591968 j2_emmc_rw=1 j2_rootrw=1` (+ boleh `j2_halt`/`j2_wdt`). Tulis ke userdata butuh konfirmasi eksplisit user + HOLD dicabut; userdata sekarang berisi root v1 KOTOR (tanpa jurnal) sehingga tulis ulang golden v2 = jalan yg disarankan.

## 2026-12-27 malam (j2_halt, golden v2, paket v2test)
- **j2_halt TERBUKTI (QEMU, kernel `mt6737t_final` = CI 52136251685) [observasi]:** `j2halt: sync selesai`, `semua tugas dibekukan`, `hfs: unmount initiated`, `unmount selesai (volume bersih)`; VH atribut `0x80000100` (unmounted=ya) pd image TANPA jurnal; tanpa panic. (Tanpa pembekuan tugas: launchd SIGBUS saat vnode root dicabut -> panic 'initproc exited' sebelum unmount selesai; `reboot_kernel` juga memicu panic itu.) Golden v2 BERJURNAL (`root-v2j.img`, mode snapshot, golden tak berubah sha256 f5710dd9...): `hfs: Initializing the journal`, 57-63 label ter-spawn dlm 120-200 dtk, `j2_halt` bersih, DKIOCSYNCHRONIZE kini ditangani.
- **Catatan ruang:** ruang bebas turun ~165 MiB dlm 2 menit pertama boot (deterministik: `freeblks 52084 -> 9827`), termasuk `swapfile0` 64 MiB; `vm_compressor=2` diterima tapi 'VM Swap Subsystem is ON' tetap. Pertimbangkan memangkas isi lagi / slack lebih besar utk golden v3.
- **PAKET HP SIAP (HOLD!):** `~/hp-ready/v2test/{boot_m3h_main.img, pack_h.bin}` = kernel `mt6737t_final` + cmdline `-v debug=0x14e cpus=1 serial=0 rd=vd0 j2_emmc=1 j2_emmc_off=7643136 j2_emmc_len=7591968 j2_emmc_rw=1 j2_rootrw=1 j2_halt=240 j2_wdt=300 j2_fbtest=1 j2_iotrace=1 j2_exittrace=1`. Urutan nanti (setelah user cabut HOLD): (1) tulis `root-v2j.img` ke userdata p29 (KONFIRMASI EKSPLISIT; potongan 512 MiB + losetup utk >=2 GiB; sha256 baca-balik f5710dd9...); (2) tulis pack->cache, loader->boot; (3) reboot, USER MELIHAT LAYAR ~25 dtk pertama (warna) ; (4) tunggu TWRP kembali (~6-7 mnt), baca last_kmsg.

## 2026-12-28 (serah-terima sesi)
Bagian 'STATUS SEKARANG' di `HANDOFF.md` ditulis ulang utk sesi baru (HOLD flash HP masih berlaku, kondisi HP, paket siap-tulis, urutan langkah, alat `scripts/hp/*`). Skrip bantu yg tadinya di /tmp kini di `scripts/hp/`.

## 2026-12-28 (uji HP #6, v2test)
Ditulis: userdata=root-v2j.img (sha256 baca-balik cocok), cache=pack_h, boot=boot_m3h_main (md5 cocok). Hasil [observasi]: layar menampilkan uji warna benar (merah, hijau, biru, putih, 8 batang); root v2 rw + jurnal dibuat (`Initializing the journal`); HP kembali ke TWRP ~95 dtk, last_kmsg (7757 B) berhenti t~30 dtk saat tulis eMMC, tanpa panic/j2halt. Penyebab reset belum diketahui.

## 2026-12-28 (sesi 8: ruang disk, golden v3, SpringBoard)
- [observasi] `swapfile0` = 128 MiB (bukan 64), dibuat kernel dlm 2 mnt pertama; sumber utama 'ruang habis' (v2: 220 MiB -> 75 MiB bebas setelah 180 dtk).
- Patch 3800 `j2_noswap=1` (vm_num_swap_files_config=0). CI 52154208393 (kernel `kernel-src/built/dl52154/kernel.release.mt6737t.unstripped`). QEMU: `j2: swapfile dimatikan`, TIDAK ada swapfile0, bebas 470 MiB setelah 240 dtk (golden 486 MiB). `j2_halt` bersih.
- GOLDEN v3 `~/ipsw-j2-iphone6-1/root-v3j.img` (stage6 = stage5 minus model Vision, Ringtones, Wallpaper, MusicUISupport, Library/Audio, PingFang/Thonburi, app AppStore/FindMyiPhone/Health/Feedback/Diagnostics*/AdPlatformsDiagnostics/FieldTest/DemoApp; `--slack-mb 486 --journal-mb 8`): 7588920 sektor (3705,5 MiB, muat p29), bebas 124418 blok, sha256 659f94242729927fa92e79e142c99785be7644fe2e7c8457545583c89e9398b8. BELUM ditulis ke HP.
- [observasi] boot 900 dtk (kernel final, swap nyala, v3): bebas 280 MiB; 11 `stacks-*.ips` (bug_type 288) bukan crash tetapi stackshot watchdog: 'X timed out connecting to identityservicesd' (accountsd, apsd, callservicesd, mediaserverd) dan 'ServiceManager bootstrap timeout'. identityservicesd hidup tapi tak menjawab (thread TH_WAIT).
- [observasi] cfprefsd, notifyd, distnoted kini berjalan. backboardd hidup (thread coreanimation render-server ada). **SpringBoard di-spawn lalu keluar xstat=0x6 (SIGABRT)** ~ di awal boot; tak ada SpringBoard-*.ips (ReportCrash tak menulis). analyticsd: tak ada 'No space left' lagi di v3 (dugaan: akibat slack kecil lama).
- Alasan abort SpringBoard BELUM diketahui: `j2_stderr` terbatas 220 baris global dan habis oleh pesan objc daemon lain. Patch 3200 diperluas: `j2_sepid=<pid>` (pid SpringBoard ~42 pada boot ini; cek `j2exec`). Build CI 52158348338 memuatnya.

## 2026-12-28 (uji HP #7: golden v3 + kernel dl52158)
Ditulis: userdata=root-v3j.img (sha256 baca-balik cocok), cache=pack v7test (md5 9e8ee310), boot=loader (md5 f4b73aa9). cmdline: `... j2_emmc_len=7588920 j2_emmc_rw=1 j2_rootrw=1 j2_halt=240 j2_wdt=300 j2_noswap=1 j2_exectrace=1 j2_exittrace=1 j2_stderr=1`.
Hasil [observasi, `~/hp-logs/last_kmsg_pass7.bin` 28 KB]: TIDAK ada reset dini (beda dgn uji #6): HP hidup sampai `j2halt` t=240 dtk -> `sync selesai`, `semua tugas dibekukan`, `unmount selesai (volume bersih)`; heartbeat berlanjut sampai t=324 dtk; TWRP kembali setelah ~390 dtk. `j2: swapfile dimatikan`. `hfs: Initializing the journal` lalu mounted rw. 74 label xpcproxy di-spawn (backboardd, SpringBoard, identityservicesd, analyticsd, CommCenter ...). Exit tak normal: SpringBoard xstat=0x6 (SIGABRT), CommCenter 0xb (SIGSEGV), launchd 0x1 x2 (boot task), sysstatuscheck 0x100, DumpPanic 0x100. Dugaan: reset dini uji #6 berasal dari swapfile0/ruang (hilang dgn j2_noswap) - belum terbukti pasti.

## 2026-12-28 (sesi 8 lanjutan: layar tahap B)
- ABI IOSurface iOS 12 + struct swap 0x278 dibongkar (`scripts/dsc_lib_j2.py`; ringkasan di DISPLAY-DESIGN.md bag. 7). Patch 4000 (`ci/xnu4903/files/J2Display.cpp`, boot-arg `j2_display=1`) dikompilasi di CI 52173254785 (sukses, tanpa galat).
- [observasi QEMU, kernel dl52173, root v3, `j2_display=1`]: `j2sf: IOCoreSurfaceRoot aktif`, `j2fb: AppleCLCD 540x960 pitch 2160 PA 0x7fafe000 surface 1`. **backboardd kini menemukan IOMobileFramebuffer**, membuka 2 user client, memanggil sel 18, 57, 7, 15, 22, 33, 4 (SwapBegin), 8 (GetDisplaySize), 5 (SwapEnd struct 632 B), 12, registerNotificationPort, 72 (notifikasi), 74 -> semua sukses; TIDAK ada abort backboardd. Belum ada layer di swap (mask 0) dan belum ada panggilan IOSurface; SpringBoard masih SIGABRT (xstat 6).
- Berikut: build 52176213211 memuat patch 3900 `j2_sigtrace=1` (backtrace crash proses user) -> baca alasan abort SpringBoard dan SIGSEGV CommCenter (HP: `j2exit[68] CommCenter xstat=0xb`).
- userdata HP dibaca (hanya baca) ke `~/hp-logs/userdata_after7.img` (di luar git): volume sehat (bebas 437 MiB), analyticsd/lockdownd/containermanagerd menulis data normal; tak ada .ips crash utk SpringBoard/CommCenter (ReportCrash tak menulis).

## 2026-12-28 (sesi 8: alasan abort SpringBoard)
Kernel dl52176 (CI 52176213211: patch 3900 `j2_sigtrace=1`, 3200 `j2_sepid`, 4000 `j2_display=1`), QEMU root v3, pid SpringBoard=42:
- [observasi] stderr SpringBoard: `libc++abi.dylib: terminating with uncaught exception of type NSException`; `j2sig[42] SpringBoard exc=10 code=0x6000000` (EXC_CRASH, SIGABRT); rantai frame: abort_message <- default_unexpected_handler <- _objc_terminate <- __terminate <- _dispatch_client_callout <- _dispatch_once_callout <- (SpringBoardServices) <- -[PTSettings initWithDefaultValues]. Slide dyld cache = 0x2145c000 (guest ini; acak per boot).
- [observasi, dibaca dari disassembly SpringBoardServices] exception dilempar oleh `FBSDisplayConfiguration *__sb__mainDisplayConfiguration()_block_invoke`: `[[FBSDisplayConfiguration alloc] initWithCADisplay:[CADisplay mainDisplay]]` lalu `[NSAssertionHandler handleFailureInFunction:...]` => **`[CADisplay mainDisplay]` = nil**. Jadi SpringBoard butuh daftar CADisplay dari render server backboardd (com.apple.CARenderServer); backboardd sudah membuka IOMobileFramebuffer (sel 4,8,5 dst. sukses) tapi display belum terdaftar di CoreAnimation. Dugaan [belum terbukti]: sel IOMFB yang jawabannya masih nol/terlalu tipis (mis. 15, 22, 33, 57, 74 dgn struct out 64 B, 12, 18) atau render server belum siap saat SpringBoard start.
- CommCenter SIGSEGV (xstat 0xb) hanya terlihat di HP, belum di QEMU; tak ada .ips. Tunggu `j2_sigtrace` di HP (uji #8).

## 2026-12-28 (uji HP #8: kernel dl52176 `j2_display=1 j2_sigtrace=1`, cache/boot v8test, userdata v3 tak ditulis ulang)
cache md5 f70ceb6a..., boot md5 74f32cdf.... Hasil [observasi, `~/hp-logs/last_kmsg_pass8.bin` 26,6 KB]: TWRP kembali ~365 dtk. Layar HP tetap logo Samsung (tak ada gambar; wajar: tanpa j2_fbtest, konsol teks dimatikan pd SwapEnd pertama, swap pertama tanpa layer).
- HP berperilaku SAMA dgn QEMU: `AppleCLCD 540x960`, backboardd memakai IOMobileFramebuffer (sel 18,57,7,15,22,33,4,8,5,12,72,74 sukses), SpringBoard SIGABRT dgn backtrace identik (CADisplay mainDisplay nil).
- **CommCenter SIGSEGV dibaca (j2sig, slide cache HP = 0x8fcfc000)**: EXC_BAD_ACCESS KERN_INVALID_ADDRESS far=0, pc=`_pthread_mutex_lock` dgn x0=0 (mutex NULL), dipanggil dari blok `ApplePDPHelperInterface::getInstance()` (`____ZN23ApplePDPHelperInterface11getInstanceEv_block_invoke+0x274`, dispatch source handler). = helper data seluler (PDP) memakai mutex yg tak terinisialisasi; jalur terkait modem. Dugaan [belum terbukti]: tak berbahaya selama tanpa modem; prioritas rendah.
- Berikut: kenapa `[CADisplay mainDisplay]` nil di SpringBoard (backboardd/CARenderServer belum mendaftarkan display).

## 2026-12-28 (hardware sentuh/periferal, dibaca dari kernel Android di TWRP, hanya baca)
[observasi sysfs]: layar sentuh = Zinitix **bt541_ts** (`sec_touchscreen`) di I2C3 (kontroler MT6737T 0x1100f000), alamat 0x20, interupsi `mt-eint 62`. Lain: PMIC/charger s2mu005 (i2c1 0x3d), fuel gauge s2mu005 (i2c2 0x3b), LCD bias IC (i2c1 0x3e), tombol: mtk-kpd (0x10003000) + gpio_keys, cap-touch grip tc305k (i2c23 0x20), sensor (bma2x2, gp2a, stk3013, akselerometer/gyro/msensor di i2c2). Untuk iOS: driver sentuh = (a) driver I2C master MTK, (b) EINT62 via GIC/EINT, (c) protokol Zinitix BT541 (baca titik sentuh), (d) layanan IOKit multitouch (AppleMultitouchSPI/IOHIDEvent). Blok besar, belum dimulai.
- [observasi QEMU, dl52182] `j2_sbdelay` (tidur di exec xpcproxy) MEMBEKUKAN launchd (posix_spawn menunggu exec) sehingga backboardd malah ikut tertunda; hipotesis SpringBoard-sebelum-backboardd belum teruji. Diganti `j2_sbgate=<detik>` (bekukan task SpringBoard sampai backboardd mengaktifkan notifikasi IOMFB / batas waktu): CI 52187214129.
- [observasi] `ensure_displays` di QuartzCore memanggil `_CASGetDisplays` (MIG ke render server com.apple.CARenderServer) -> nil bila render server belum terjangkau/belum berisi display.
- syslogd crash sekali (SIGBUS, instruction abort translation fault, pc=0x1012c9498) hanya pada run dgn jeda 60 dtk; tak berulang -> diduga efek samping launchd terblokir; pantau.

- [observasi QEMU, CI 52191381601, `j2_sbgate`] SpringBoard dibekukan 1 dtk setelah exec, backboardd naik penuh (IOMFB sel 57, 5, 72), SpringBoard dilepas SETELAH itu, tetap abort identik (`[CADisplay mainDisplay]` nil). Hipotesis urutan-start GUGUR. Berikut: patch 4200 `j2_xpctrace=<pid>` (cetak pesan XPC SpringBoard ke launchd + balasan) utk melihat apakah lookup `com.apple.CARenderServer` gagal (error launchd) atau render server memang kosong.

- [observasi, CI 52199143171 `j2_xpctrace`] SpringBoard: lookup `com.apple.CARenderServer` SUKSES (balasan kompleks 84 B berisi port); check-in backboardd juga sukses. Jadi render server terjangkau tetapi `_CASGetDisplays` kosong. **Akar: IOMFB sel 0x12 (`iomfb_populate_display_infos`, nilai keluar harus 1 = layar utama) kita jawab 0** (stub default) -> backboardd tak punya layar utama -> daftar CADisplay kosong. Perbaikan: sel 0x12 -> 1, sel 0x1c (dot pitch) -> 220. Build berikut.

- **[observasi QEMU, CI 52203786917, IOMFB sel 0x12=1] SpringBoard TIDAK abort lagi** (hidup sampai j2_halt 470 dtk; `[CADisplay mainDisplay]` kini berhasil). backboardd memanggil sel 18 (ya), 57, 7, 15, 22, 8, 33, 74. Belum ada `j2sf` create / `j2fb: swap` berlayer dlm 470 dtk (QEMU 1 core lambat; SpringBoard masih start). Yang keluar abnormal hanya CommCenter (SIGSEGV far=0x10, beda dari far=0 sebelumnya). Berikut: uji HP #9 (j2_halt lebih panjang) utk melihat apakah SpringBoard menggambar.

## 2026-12-28 (uji HP #9: kernel dl52203 `j2_display=1`, j2_halt=900, cache/boot v9test md5 94dd6e5f/e39766b7)
[observasi, `~/hp-logs/last_kmsg_pass9.bin` 25 KB] HP hidup 900 dtk, halt bersih (unmount selesai), TWRP kembali ~1030 dtk. SpringBoard TIDAK abort (hidup sampai halt). Layar tetap logo Samsung. Tapi urutan IOMFB backboardd berubah setelah sel 0x12=1: kini 18,57,7,15,22,8,33,(MobileGestalt sel 28),74 lalu BERHENTI - tak ada SwapBegin/SwapEnd(4/5), tak ada notifikasi (72), tak ada panggilan IOSurface sama sekali. Diduga backboardd menunggu sesuatu setelah sel 74 (SupportedFrameInfo, struct out 64 B kita nolkan) atau layanan lain (GPU/IOAcceleratorES, AppleM2Scaler, backlight).

## 2026-12-28 (AKAR SpringBoard/backboardd tak menggambar: AppleKeyStore hilang)
- [observasi, `j2_threaddump` (CI 52218252544) QEMU t=400 dtk; simbolisasi: slide cache dari `_mach_msg_trap`=0x180a580ec] thread utama SpringBoard DAN backboardd terblokir di `dispatch_mach_send_and_wait_for_reply` <- `_xpc_connection_activate_if_needed` <- `_send_sync_xpc_message` <- `_commonSystemContainerPathOperation` (SpringBoard: `MCConfigurationProfilesSystemGroupContainer`; backboardd: `BSSystemSharedDirectoryForCurrentProcess`) = menunggu BALASAN containermanagerd. backboardd thr 333 juga menunggu coremedia virtualframebuffer xpc. Render server (`CA::Render::Server::server_thread`) dan `CA::WindowServer::IOMFBServer` hidup, menganggur.
- [observasi, stackshot lama `stacks-*161259*.ips`, simbolisasi biner cache tak-geser] containermanagerd (pid 51) thread utama macet di `_get_device_lock_state` <- `_get_aks_client_connection` <- `_copy_aks_client_connection` <- `CFRunLoopRun` (menunggu layanan IOKit **AppleKeyStore** muncul); com.apple.datamigrator macet sama (`MKBAssertionRegisterClass` -> `aks_assert_consume` -> `get_aks_client_connection`). iotrace sebelumnya: `IOProviderClass=AppleKeyStore n=0`. Konsisten dgn temuan eshard (iOS 14 QEMU): backboardd/SpringBoard menunggu datamigrator.
- Penomoran selektor libaks iOS 12 (`dsc_ioconnect_j2.py MobileKeyBag`) = penomoran proyek sweet utk yg dibutuhkan. Patch 4400 `J2KeyStore.cpp` (boot-arg `j2_keystore=1`): AppleKeyStore tanpa passcode/terbuka. Sel `__get_device_state` belum terbaca (selektor dari parameter) -> dilog (`j2aks:`) utk iterasi.
- Patch 4300: nama proses dipendekkan ke p_comm 16 huruf (containermanage, com.apple.datamig) agar containermanagerd/datamigrator ikut dump.

- [observasi QEMU, CI 52223782311 `j2_keystore=1`] AppleKeyStore AKTIF: keybagd, containermanagerd, wifid, dmd, securityd, UserEventAgent membuka user client (sel 0, 0x11 device state struct out 82 B, 7, 0xe) semua sukses -> containermanagerd tak macet lagi. backboardd maju lebih jauh (IOMFB sel 6, 27/17 gamma 3084 B, 50, 72) lalu **SIGSEGV pc=0x1816200** = 32 bit rendah refcon 0x101816200: notifikasi vsync dikirim dgn `setAsyncReference64` 4-arg yg TIDAK menyalakan kIOUCAsync64Flag -> pesan format 32-bit -> klien 64-bit lompat ke alamat terpotong (dibaca dari `_sendAsyncResult64` + disassembly IODispatchCalloutFromMessage). Perbaikan: varian 5-arg (dgn task).

## 2026-12-28 **GAMBAR PERTAMA: logo Apple dari backboardd lewat jalur layar kita (QEMU, CI 52229583570)**
[observasi] kernel dl52229, root v3, `j2_display=1 j2_keystore=1`: backboardd tidak crash lagi; `j2sf: create id 2 540x960 fmt 0x42475241 bpr 2304` (sel 13, 0, 26, 9, 22, 5, 2, 3, 33), `create id 3`, `j2fb: swap 1 layer 0 surf 2 ... mask 0x80000007` dan `swap 2 layer 0 surf 3 mask 0x1`; salinan CPU ke framebuffer -> `fb.png` QEMU = logo Apple putih di latar hitam (splash backboardd) tepat di tengah 540x960. Arti rect A/B terbukti benar (A=src, B=dst, 0,0 540x960). SpringBoard hidup, belum menggambar (masih menunggu: thread utama di mach_msg; datamigrator/containermanagerd sudah dapat AppleKeyStore). Screenshot: `~/hp-logs/shots/qemu_applelogo.png` (di luar git).

## 2026-12-28 UJI HP #10 (kernel dl52229, j2_display=1 j2_keystore=1): **LOGO APPLE TAMPIL DI LAYAR HP ASLI** (laporan user: logo Apple + bar 'loading', bar tidak bergerak)
[observasi, `~/hp-logs/last_kmsg_pass10.bin` 65 KB] backboardd membuat surface 540x960 berulang (415 create dlm ~15 mnt) dan swap berlayer; create akhirnya gagal `0xe00002bd` (kIOReturnNoMemory: batas wired 200 MB habis) = **kebocoran IOSurface** (surface tak dibebaskan) -> frame baru berhenti -> bar loading tampak macet. Bar = progress migrasi data (datamigrator) [dugaan]. Thread dump t=700 tak tersimpan (ring log terlimpas oleh log create). Perbaikan sementara: penghitung selektor + `j2sf: stat creates= live= wired= rel_ok= rel_miss= sel1 sel4 sel5 sel20 sel21 sel33 sel34` tiap 16 create utk menemukan jalur pelepasan yg kurang.

## 2026-12-28 UJI HP #11 (kernel dl52244, statistik IOSurface) - bar loading Apple tak bergerak (laporan user)
[observasi, last_kmsg_pass11.bin] `j2sf: stat` per 16 create: creates 16..432, live naik 6->95 lalu macet di 95 (wired 203040 KB = batas 200 MB), rel_ok hanya 11->15, sel1(release)=15, sel5=94 (~1 per create), sel33=1, sel4/sel20/sel21/sel34=0. = CoreAnimation membuat 1 IOSurface baru per frame dan hampir tak pernah melepas/menggunakan ulang. Thread dump t=420 hilang lagi (ring 64 KB tertimpa log create gagal tiap panggilan; diperbaiki: log kegagalan dibatasi 6x).
Temuan RE (dyld cache iOS 12): kolam buffer CA memakai `buffer_is_unused(CABackingStoreBuffer*)`: bila `buf+16` (penghitung/pelacak swap-in-flight) non-null -> unused = (*([buf+16]+24) == 0), selain itu `!IOSurfaceIsInUse` (use count di halaman state +0x14). IOSurface use count = selektor 0xe (inc, in 1) / 0xf (dec) -> kernel kita TIDAK memperbarui halaman state. Notifikasi vsync (tipe 5, callback `IOMobileFramebufferVsyncNotifyFunc(refcon,result,args)` -> CA `IOMFBServer::vsync_callback(fb,a,b=timestamp,c,ctx)`) formatnya benar (b=x2=timestamp). FrameInfo/ChangeFrameInfo/SupportedFrameInfo dipakai hanya `EAGLServer` (jalur GPU), bukan CPU. Dugaan [belum terbukti]: tracker `buf+16` tak pernah turun karena penyelesaian swap tak ditandai; langkah: cari penulis `buf+16` dan pengurangnya, atau terapkan use count di halaman state (sel 0xe/0xf) + lihat apakah CA memakai ulang.

- Koreksi analisis (setelah laporan user: bar tak bergerak SEJAK AWAL): kebocoran surface BUKAN penyebab bar diam (95 frame pertama seharusnya sudah menggerakkan bar). Bar = progres datamigrator [dugaan] yg tak maju. Prioritas: (1) thread dump datamigrator (log kini tak banjir), (2) use count state page sel 0xe/0xf diterapkan (patch), batas wired 320 MB.

## 2026-12-28 datamigrator = BKSAlternateSystemApp; bar = PUIProgressWindow-nya
[observasi, strings `com.apple.datamigrator`] progress window (logo Apple + bar) digambar oleh datamigrator sendiri (`PUIProgressWindow`, `_progressFraction` + peluruhan asimtotik). Ia punya jalur 'Deferring plugin execution until com.apple.migration.executePlugins darwin notification arrives' (string hanya ada di biner itu; pemosting belum ditemukan; ada `waitForExecutePluginsSignalMarkerPref`) dan mengimpor `MKBDeviceUnlockedSinceBoot` (= aks_get_lock_state bit 2; kita jawab 4 -> benar). `j2aks`: datamigrator memanggil sel 0x22 -> `kIOReturnUnsupported` (stash load); SpringBoard sel 0x23. Perbaikan: sel stash 0x21..0x25,0x33,0x35,0x36 dan 0x23 dijawab sukses (nol).
Log HP (last_kmsg) berhenti merekam saat bufer 64 KB penuh (BUKAN ring ekor) -> dump thread detik ke-400/585 tak tertangkap; statistik surface dibatasi 24 baris.

## 2026-12-28 UJI HP #13 (kernel dl52262; stash AKS sukses; dump t=300) - RANTAI PENAHAN SpringBoard terbaca
[observasi, simbolisasi slide 0x2a0ec000] SpringBoard thr utama: `-[BKSSystemApplication start]` -> `-[BKSSystemApplicationClient checkInAndWaitForDataMigration:]` (XPC sinkron ke backboardd, menunggu). backboardd: thr 391 `___DMCopyOrderedPluginIndentifiers_block_invoke` -> `dispatch_semaphore_wait` (menunggu balasan com.apple.datamigrator), thr 335 `dispatch_group_wait`, thr 425 `vfbremote_connect` -> XPC menunggu layanan coremedia virtualframebuffer (mediaserverd). mediaserverd (pid 17) SIGABRT (xstat 6) + kernel: 'denied attempt to escape CPU monitor (missing required entitlement)'. Bar loading = progres datamigrator tak maju (jendela PUIProgressWindow di datamigrator). datamigrator tak muncul di dump: filter p_comm saya salah (17 huruf; p_comm=16 'com.apple.datami'). Perbaikan 4300: awalan 'com.apple.datam' + 'mediaserverd'. Berikut: stderr mediaserverd (`j2_stderr=1 j2_sepid=17`) + dump datamigrator.

## 2026-12-28 UJI HP #14 (kernel dl52273 = CI 52273742324; cmdline + `j2_stderr=1 j2_sepid=17`; commit b042b36)
[observasi] Build sukses; pack md5 a21ca6f3..., loader md5 7087f208... (paket `~/hp-ready/v14`), cache+boot ditulis, baca-balik COCOK, userdata tetap golden v3 (tak disentuh). HP di-reboot atas izin user; laporan user: bar loading tetap diam. `hp_wait_twrp.sh` menyimpan `~/hp-logs/last_kmsg_pass14.bin` begitu TWRP kembali (~1030 dtk setelah reboot) - hasil BELUM dianalisis saat sesi ini ditutup.
[observasi, koreksi hipotesis] Pesan kernel 'denied attempt to escape CPU monitor' (mediaserverd) hanya `printf` peringatan di `osfmk/kern/task_policy.c:2820`; kode tetap lanjut (batas dikecilkan). BUKAN penyebab SIGABRT mediaserverd -> alasan abort sebenarnya masih dicari lewat stderr (`j2_sepid=17`; pid bisa bergeser, cek log exec/exit).

## 2026-12-28 HASIL UJI HP #14 (last_kmsg_pass14.bin 49 KB; TWRP kembali ~720 dtk; halt bersih tak tercapai karena log penuh? - cek)
[observasi]
- **mediaserverd (pid 17) dibunuh JETSAM, bukan abort**: `memorystatus: killing_top_process pid 17 [mediaserverd] (vm-pageshortage 14) - memorystatus_available_pages: 10631` pada t=112 dtk, `xstat=0x9`. Sebelumnya jetsam membunuh AppleCredentialManagerDaemon, lockdownd, atc, keybagd, mobiletimerd, misd, pfd, nanoregistryd, nsurlsessiond, ContextService, tccd, ptpd. Pemicu = kebocoran IOSurface: `j2sf: stat creates=256 live=152 wired=326160KB rel_ok=0 sel1=0 sel5=151` (batas wired 320 MB tercapai; tanpa swap, RAM habis). Setelah batas tercapai CoreAnimation mengulang `create` yg gagal 0xe00002bd >2500x (busy loop). backboardd menunggu `vfbremote_connect` (layanan di mediaserverd) -> mati-nya mediaserverd menahan backboardd. => **kebocoran surface BUKAN sekunder**: ia membunuh mediaserverd + daemon lain (koreksi catatan sebelumnya).
- Urutan create backboardd: swap id 3..24 masing-masing surface baru (22 swap), lalu 20 create tanpa swap (id 30-49), lalu batas. `sel1`(release)=0, `sel5`=151.
- mediaserverd stderr (`j2se`, 'j2_stderr'): libMobileGestalt gagal `copyDeviceTreeProperty(IODeviceTree:/arm-io soc-generation)` (properti ADT hilang -> tambahkan di `mkadt_j2.py`), 'Could not retrieve region info'/'region code' (MobileGestalt/registry), 'couldn't create the eagl context' (GPU, wajar), 'HDR: using non-parametric tone curve'. mediaserverd membuat IOSurface YCbCr 128x128 fmt 0x34323066 (420f, 2 plane) dan 'b3a8' BGRA - jalur IOSurface kita menerimanya (-> 0x0).
- datamigrator (pid 78) t=300 dtk, slide cache 0x222fb40f4-0x180a580f4, ASLR exe 0x464000 (tervalidasi: semua return addr didahului BL): thr utama idle di `NSRunLoop run` <- `_xpc_objc_main`; thr 442 `DMXPCConnection _handleMessage:` -> `dispatch_semaphore_wait` (kode app 0x10000fb88 unslid: `dispatch_semaphore_wait(x26, FOREVER)`); thr 443 blok antrian -> `dispatch_semaphore_wait` (app 0x1000112e8 unslid, jg FOREVER). Jadi datamigrator MENUNGGU hasil async (kemungkinan balasan dari layanan lain: migrationpluginwrapper / plugin / daemon yg di-jetsam) di dalam penanganan pesan DMXPCConnection dari backboardd. Penyebab pastinya belum terbukti; kemungkinan besar efek samping jetsam (daemon mati) - ulangi setelah kebocoran surface diatasi.
- Pesan 'denied attempt to escape CPU monitor' = peringatan saja (task_policy.c:2820).
- Di luar fokus: locationd SIGABRT(xstat 6), CommCenter SIGSEGV (modem), kernel_task exc=13 dari j2sig (dilaporkan, abaikan).
**Langkah berikut (urut):** (1) hentikan kebocoran/pemborosan memori surface: pelajari bagaimana CA memutuskan buffer 'unused' (`buffer_is_unused`, pelacak `buf+16`, use count state page +0x14) dan siapa yg menaikkan/menurunkan use count pada IOMFB asli (dugaan: driver IOMFB menaikkan use count surface saat swap/scanout lalu menurunkannya setelah layer diganti) -> terapkan di SwapEnd/SwapBegin kita; sementara: surface TIDAK di-wire penuh (non-wired/lazy) dan batasi create; (2) tambah `soc-generation` & properti ADT lain yg diminta MobileGestalt; (3) uji ulang HP, lihat apakah mediaserverd hidup dan datamigrator maju.

## 2026-12-28 (sesi 10: analisis kebocoran surface, mitigasi cincin) - belum diuji di HP
[observasi, disassembly dyld cache iOS 12 via `scripts/dsc_lib_j2.py` + `scripts/dsc_callers_j2.py` baru]
- `IOSurfaceIsInUse` = `*(state_page+0x14) != 0` (client+96 = halaman state). Kolam buffer backing-store CA (`buffer_is_unused`) memakainya; TETAPI halaman layar (display page) CA di backboardd TIDAK lewat jalur itu: `IOMFBDisplay::current_page_surface` (0x1854971e0) memakai ulang surface cache di objek halaman `U+0x20` bila lebar/tinggi/format/`protection_options`(state+0x28)/flag cocok, selain itu `Display::allocate_surface` (0x18534b434) mencari daftar bebas (`Display+168`) lalu `create_surface`. Surface masuk daftar bebas hanya bila refcount (u16 `+60`) -> 0 DAN flag `0xc00`; selain itu refcount 0 -> destruktor -> `IOSurfaceRelease` (sel 1). Kita lihat sel 1 = 0 => refcount TIDAK PERNAH 0 (atau semuanya masuk daftar bebas dan tak cocok).
- Pelepasan referensi slot swap ada di `IOMFBDisplay::can_update_` (0x185495534): loop slot (stride 0x30 mulai `this+0x268`), `SwapWait(fb, id_dari_SwapBegin)` lalu unref surface `slot+0x278`. Id swap dari `SwapBegin` disimpan di `slot+0x280`. `_kern_SwapWait` = sel 6 {id, flag, 0} (kita jawab sukses). Penyebab pasti refcount tak turun BELUM ketemu.
- Sel IOSurface 0x15 (`IOSurface::change_tiled` memanggilnya) tak pernah dipanggil; sel 0xe/0xf (use count) tak dipanggil backboardd.
- Properti ADT `/arm-io soc-generation` pada n51ap asli = string "H6" (A7) -> `scripts/mkadt_j2.py` kini menambahkannya (libMobileGestalt memeriksa tipe: 'illegal type').
**Mitigasi (patch 4000, `J2Display.cpp`)**: boot-arg `j2_sfring=N`: surface backboardd >=1 MB (halaman layar) didaur ulang lewat cincin N blok memori (surface ke-k berbagi blok dgn ke-(k-N); id & pemetaan klien tetap unik). Memori halaman terbatas N x 2,1 MB (N=8 -> 17 MB) tidak peduli CA melepas atau tidak. Diagnostik: baris `j2sf: stat ... ring= alias= oldswap=` tiap 64 create (maks 24 baris); `oldswap` = berapa swap memakai surface yg lebih tua dari N create (jika >0 CA memang memakai ulang yg lama -> cincin berisiko menimpa isi). Cmdline uji #15: `j2_stderr/j2_sepid` dibuang (muat), `j2_sfring=8` ditambah. Batas id 4096 (id tak pernah dilepas CA) ~ 49 menit pada 1,4 fps.

## 2026-12-28 UJI HP #15 disiapkan (CI 52300202556 sukses, kernel `kernel-src/built/dl52300`)
Pack v15 md5 35dfbaab..., loader md5 25cf458e... (`~/hp-ready/v15`; cmdline memuat `j2_sfring=8`), cache p27 + boot p14 ditulis, baca-balik COCOK; userdata tak disentuh (golden v3). HP masih di TWRP, MENUNGGU izin user utk `adb reboot`. Lalu: `scripts/hp/hp_wait_twrp.sh ~/hp-logs/last_kmsg_pass15.bin 30`. Catatan: unduhan artefak terputus 25x percobaan; sisa 33 KB diselesaikan dgn `curl -C -` manual.

## 2026-12-28 HASIL UJI HP #15 (kernel dl52300, `j2_sfring=8`) + AKAR KEBOCORAN KETEMU
[observasi, `last_kmsg_pass15.bin` 40 KB; TWRP kembali ~755 dtk; laporan user: bar tetap diam]
- Mitigasi cincin BERHASIL menahan memori: `wired=0KB`, TANPA jetsam (tak ada `memorystatus: killing`), mediaserverd (pid 17) dan SpringBoard (42) hidup sampai halt, halt bersih. `oldswap=0` (CA tak memakai surface lama). Tapi bar tetap diam => jetsam BUKAN satu-satunya penyebab.
- **Ledakan create**: mulai t~106 dtk CA membuat ~50 surface/dtk (1536 create dlm 30 dtk, `rel_ok` hanya 11); id 4096 habis ~t=240 dtk (`0xe00002be` = NoResources). Jadi bukan 1 surface/frame melainkan lingkaran liar.
- Dump thr (t=300, slide cache 0x2ce2c000) backboardd thr 373 (RUNNING): `IOMFBDisplay::begin_update` -> `IOMFBDisplay::allocate_buffer(Page*,bool,uint)` -> `_kern_SurfaceIsReplaceable` (IOMFB sel 0x31 = 49, scalar in [id], scalar out [bool], dipanggil dari vsync_callback).
- **AKAR**: disassembly `allocate_buffer` (0x185496524): utk tiap Page yg ada di daftar `this+800`, CA memanggil `IOMobileFramebufferSurfaceIsReplaceable(fb, iosurf, 0, &out)` (out awal 1); bila call sukses dan out==0 halaman DILEWATI; bila tak ada halaman cocok -> alokasi Page (0x88 B) + surface baru. Kita menjawab out=0 (stub default) => SEMUA halaman dianggap 'sedang tampil' => halaman baru tiap panggilan => kebocoran tak terbatas. Perbaikan: sel 0x31 -> out[0]=1 (scanout kita salin-piksel saat SwapEnd, jadi aman). Berkat ini analisis `current_page_surface`/refcount sebelumnya (sesi 10) tak lagi relevan; cincin `j2_sfring` dipertahankan (16) hanya sbg jaring pengaman.
- datamigrator (pid 79) t=300: thr 427 `NSRunLoop run` (idle), thr 439/440 `DMXPCConnection _handleMessage` (state 0x41, menunggu), thr 488 idle. containermanagerd idle. Yaitu datamigrator MENUNGGU kiriman/trigger tambahan (bukan macet pada IOKit); belum diketahui apa.
- Cmdline #16: `j2_halt=240 j2_wdt=300 j2_threaddump=180 j2_sfring=16` (uji dipersingkat ~5 mnt), tanpa stderr/sepid.
- [observasi RE datamigrator, uji #15, slide exe 0x7e4000] thr 439 (`DMXPCConnection _handleMessage:`) = menunggu 'Waiting for migration completion signal' (semaphore FOREVER, timer 100 ms memperbarui `_progressFraction` bar); thr 440 = `runPluginAtPath:withContext:completion:` (XPC ke **com.apple.migrationpluginwrapper.xpc**, layanan XPC di DataMigration.framework) lalu `dispatch_semaphore_wait` FOREVER (watchdog `_shouldWatchdogPluginsAfterTimeout`). Jalur 'Deferring plugin execution until com.apple.migration.executePlugins' (0x10000def4) TIDAK sedang menunggu. Kesimpulan [dugaan kuat]: bar diam = plugin pertama menunggu balasan migrationpluginwrapper yg tak pernah datang (wrapper tak ter-spawn / crash / tak menjawab). Uji #16 menyalakan `j2_exectrace=1` (cmdline 249 B) utk melihat apakah wrapper di-exec dan keluar (xstat).

## 2026-12-28 UJI HP #16 disiapkan (CI 52317480957 sukses, `kernel-src/built/dl52317`)
Memuat IOMFB sel 0x31=1 (akar kebocoran), `j2_sfring=16`. Pack v16 md5 b7e773d4..., loader md5 168cb788... (`~/hp-ready/v16`), cache p27 + boot p14 ditulis, baca-balik COCOK, userdata tak disentuh. Cmdline: `... j2_halt=240 j2_wdt=300 j2_noswap=1 j2_exittrace=1 j2_exectrace=1 j2_display=1 j2_keystore=1 j2_sigtrace=1 j2_threaddump=180 j2_sfring=16`. HP di TWRP, menunggu izin user utk `adb reboot`; lalu `scripts/hp/hp_wait_twrp.sh ~/hp-logs/last_kmsg_pass16.bin 15`. Cari: baris `j2sf: stat` (creates tak meledak, live kecil), exec/exit `migrationpluginwrapper` (p_comm 'com.apple.migrat'), apakah bar/SpringBoard maju.

## 2026-12-28 HASIL UJI HP #16 (kernel dl52317: IOMFB sel 0x31 = 1) - KEBOCORAN SURFACE TERATASI
[observasi, `last_kmsg_pass16.bin` 45,6 KB; TWRP kembali ~365 dtk; laporan user: bar tetap diam, layar logo Apple + bar]
- backboardd kini hanya membuat 2 surface layar (id 2 dan 14) sepanjang uji; mediaserverd 16 surface kecil; TIDAK ada baris `j2sf: stat` (<64 create), tanpa jetsam, tanpa NoResources. Perbaikan sel 0x31 terbukti: CA memakai ulang halaman.
- Linimasa (hb): SpringBoard/backboardd/containermanagerd di-exec t~18 dtk; **datamigrator (pid 79) baru di-exec t=88 dtk; migrationpluginwrapper (pid 83) di-exec t=102 dtk dan TIDAK keluar** (tak ada `j2exit[83]`). Dump t=180: datamigrator thr 434 `_handleMessage` menunggu 'migration completion', thr 435 menunggu balasan `runPluginAtPath:withContext:completion:` dari wrapper (semaphore FOREVER); SpringBoard thr utama `checkInAndWaitForDataMigration`; backboardd thr 421 `___DMCopyOrderedPluginIndentifiers_block_invoke` menunggu datamigrator; **containermanagerd thr 308 SEDANG BERJALAN (state 0x4) di `fts_open/fts_build`** (menelusuri direktori; CPU 1 core, eMMC lambat). Jadi sebagian 'macet' mungkin hanya LAMBAT (wrapper/containermanagerd sibuk); uji #16 dihentikan t=240 mungkin terlalu dini.
- Crash/keluar lain: CommCenter SIGSEGV (xstat 0xb), locationd SIGABRT (6) - diabaikan.
- Rencana #17: dump `com.apple.migrat` (wrapper) + stderr wrapper (`j2_stderr=1 j2_sepid=83`), dump ringkas berulang tiap 80 dtk (`j2_tdevery=80`, patch 4300: hanya containermanagerd/datamigrator/wrapper), `j2_halt=420 j2_wdt=480` agar tahu apakah bar akhirnya maju bila diberi waktu. Alat baru: `scripts/j2td_sym.py LOG.txt [PID..]` (simbolisasi dump dari teks log).

## 2026-12-28 (sesi 10, bagian akhir: bundel kernel #17 + pelajaran dari proyek sweet)
Rujukan: `../NOTES.md` (proyek sweet, iOS 16 di HP lain, user yg sama) sudah memecahkan masalah serupa; pelajarannya dipakai di sini:
1. **Migrasi data di cpus=1 memakan 30-60+ menit** dan hasilnya selesai (bar penuh) bila CPU tak dihabiskan CoreAnimation: sweet menurunkan kecepatan salin panel (patch 0056) karena backboardd menggambar bar ~58 Hz. Kita: periode vsync palsu kini bisa diatur `j2_vsync_hz` (default **10 Hz**, dulu 60) di `J2Display.cpp` => CA menggambar <=10 fps, salinan layar <=10x/dtk. Log `j2fb: vsync N Hz`. => kemungkinan besar 'bar diam' di uji #14-#16 sebagian hanyalah migrasi lambat.
2. **Penyebab migrasi berulang tiap boot: tak ada IOPlatformUUID** (xnu hanya menghitungnya di `IOPlatformExpert::registerNVRAMController`, tak dipanggil di platform kita) => `gethostuuid` gagal => preferensi `kCFPreferencesCurrentHost` (berkas `Preferences/ByHost/...<UUID>.plist`) tak bisa ditulis => datamigrator tak bisa mencatat `LastSystemVersion` (sweet: 'ROOT CAUSE of the endless migration'). Patch baru **4500** (`ci/xnu4903/patches/4500-j2-platform-uuid.sh`) menerbitkan `IOPlatformUUID` dari J2PlatformExpert::start (SHA1 namespace, algoritma identik xnu) dari `/chosen` `unique-chip-id`+`chip-id`. UUID kita (dihitung offline) = **DADAABE2-5CC8-58EF-931E-AC4FBE6E862A**. Kernel mencetak `j2: IOPlatformUUID ...` saat boot (cek cocok).
3. Sweet juga mengisi `LastSystemVersion` di `/var/mobile/Library/Preferences/com.apple.migration.plist`, `.../ByHost/com.apple.migration.<UUID>.plist` (huruf besar dan kecil) dan `com.apple.DataMigration.plist` (milik mobile 501:501, 0600) supaya migrasi dilewati. Untuk iOS 12.5.8 nilai = **16H88**. Penyiapan golden v4 (berkas ini + `.migrator` tak perlu) dikerjakan offline (`scripts/mkgolden_v4.sh`), TIDAK ditulis ke HP tanpa konfirmasi eksplisit user.
4. Dump thread: patch 4300 + `j2_tdevery` (dump ringkas berulang containermanagerd/datamigrator/migrationpluginwrapper); cmdline #17: `j2_halt=420 j2_wdt=480 j2_threaddump=170 j2_tdevery=80 j2_stderr=1 j2_sepid=83` (tanpa sigtrace/exectrace/sfring).
Catatan sweet lain yg belum diterapkan (cadangan): patch 0057 (buang `config_ext_resolver` -> ACL container installcoordinationd), pindahkan `/Library/Audio/Plug-Ins/HAL/VirtualAudio.plugin` bila mediaserverd SIGSEGV (belum terlihat di iOS 12).

## 2026-12-28 GOLDEN v4 SIAP (offline, BELUM ditulis ke HP)
`scripts/mkgolden_v4.sh` -> `~/ipsw-j2-iphone6-1/root-v4j.img`: 7588920 sektor (= j2_emmc_len, sama persis dgn v3; `mkhfsx_j2.py --slack-mb` kini boleh pecahan), 948615 blok, bebas 124413 blok, **sha256 24befa102d42273626ba9c2d0929513aec4559352e4deb54c168e564bc962b8b**. Beda dari v3: `com.apple.migration.plist`, `com.apple.DataMigration.plist`, `ByHost/com.apple.migration.<UUID besar/kecil>.plist` (LastSystemVersion=16H88; mobile 501:501, 0600; 7zz memverifikasi berkas ada). Menulis: `J2_CONFIRM_USERDATA=ya scripts/hp/hp_write_userdata.sh ~/ipsw-j2-iphone6-1/root-v4j.img 24befa10...` HANYA setelah konfirmasi eksplisit user. Ruang disk host tinggal ~1 GB (hapus root-v2j.img / root-full31ro.img / hp-logs/userdata_after7.img bila perlu, dgn izin).

## 2026-12-28 koreksi build #17 (CI 52329049114)
Patch 4500 GAGAL diam-diam di CI (`AssertionError: jangkar J2PlatformExpert::start tidak unik/ada`): patch 0700/1400 menyisipkan baris antara `publishResource("IORTC")` dan `kprintf("start OK")`, jadi jangkar dua baris tak cocok; `build.sh` tak berhenti saat skrip patch gagal (periksa `grep -n Traceback` di log CI SETELAH tiap build!). Jangkar kini hanya `publishResource("IORTC", this);` (divalidasi lokal terhadap rantai 0200+0700+1400+4500 pada salinan xnu asli). Build #18 diulang. Kernel #17 (dl52329) tetap berisi vsync 10 Hz + dump ulang, tanpa IOPlatformUUID.

## 2026-12-28 PACK v17 SIAP (CI 52334054393 sukses, tanpa Traceback; kernel `kernel-src/built/dl52334`) - BELUM ditulis ke HP
Kernel memuat (diverifikasi via strings): `j2: IOPlatformUUID` (patch 4500), `j2fb: vsync` (10 Hz), `j2td: ulang` (dump ulang). Pack `~/hp-ready/v17/pack_h.bin` md5 c7430b9992fdf180edbb090c96eb130b, loader `boot_m3h_main.img` md5 723ae2057f2209e4b6d10a6ead918a96 (cmdline `... j2_halt=420 j2_wdt=480 j2_noswap=1 j2_exittrace=1 j2_display=1 j2_keystore=1 j2_threaddump=170 j2_tdevery=80 j2_stderr=1 j2_sepid=83`). HP tak disentuh (kabel dipakai user). Saat HP tersedia: `scripts/hp/hp_flash_bootcache.sh ~/hp-ready/v17/pack_h.bin ~/hp-ready/v17/boot_m3h_main.img` (TWRP) -> tanya user -> `adb reboot` -> `scripts/hp/hp_wait_twrp.sh ~/hp-logs/last_kmsg_pass17.bin 15` -> baca: `j2: IOPlatformUUID DADAABE2-...` (harus cocok), `j2fb: vsync 10 Hz`, dump ulang (`python3 -I scripts/j2td_sym.py LOG.txt 79 83 51`), stderr wrapper (`j2se`).

## 2026-12-29 HASIL UJI HP #17 (kernel dl52334, pack v17, userdata = v3 lama)
[observasi, `last_kmsg_pass17.bin` 51231 B; TWRP kembali ~670 dtk; laporan user: bar tetap diam]
- Kernel benar: `j2: IOPlatformUUID DADAABE2-5CC8-58EF-931E-AC4FBE6E862A` (cocok hitungan offline), `j2fb: vsync 10 Hz (100000 us)`, dump ulang `j2td: ulang` pada t=250/330/410/490.
- **Wrapper (pid 84, `com.apple.migrat`) TIDAK macet, ia bekerja pelan**: thr 523 berganti-ganti di `+[IXPlaceholder placeholderForRemovableSystemAppWithBundleID:client:installType:error:]` (baca Info.plist bundel app: `NSData initWithContentsOfFile`, lalu `-[IXPlaceholder setConfigurationCompleteWithError:]` / `-[IXAppInstallCoordinator setPlaceholderPromise:error:]` = XPC SINKRON ke installcoordinationd). Yaitu plugin migrasi 'pasang placeholder app sistem yang bisa dihapus' sedang mengulang tiap app, tiap app butuh beberapa XPC sinkron + baca berkas di eMMC dgn 1 CPU. Thr lain: runloop idle. Thr 1023/1344 muncul-hilang (thread kerja baru).
- Tak ada `j2exit` datamigrator/wrapper. Bar masih diam sampai t=490 dtk (batas uji). Jadi dugaan 'migrasi hanya lambat' menguat (bukan deadlock IOKit); 10 Hz saja belum cukup cepat dlm 8 menit.
- Keputusan: lanjut uji #18 = kernel/pack v17 yang sama + **golden v4** (LastSystemVersion=16H88 -> migrasi dilewati). User memberi izin eksplisit ("gpp lanjut golden v4", "hp udah balik ke twrp, lanjut") utk menulis ke userdata p29 (sha256 24befa10...2b8b). Log penulisan: `~/hp-logs/write_v4.log`.
- Insiden kecil: `adb kill-server` saya jalankan saat `hp_wait_twrp.sh` masih tidur 3 dtk; log kmsg disimpan manual (51231 B) dan skrip kemudian menulis ulang berkas yang sama dgn isi identik. Hindari restart server adb saat skrip tunggu berjalan.

## 2026-12-29 HASIL UJI HP #18 (pack v17 + golden v4 di userdata p29 sha256 24befa10..., baca-balik COCOK)
[observasi, `last_kmsg_pass18.bin` 60287 B; TWRP kembali ~515 dtk; laporan user: bar masih diam]
- Catatan proses: percobaan reboot pertama GAGAL menguji iOS karena `heimdall flash --boot` (pasang TWRP) menimpa loader v17 di `boot`; HP naik ke TWRP lagi. Setelah TWRP dipasang, SELALU tulis ulang cache+boot (`hp_flash_bootcache.sh`) sebelum reboot. Penulisan v4 pertama terputus (sesi Claude tertutup) lalu ditulis ulang penuh dgn `setsid nohup` (aman).
- Kernel sama dgn #17 (UUID cocok, vsync 10 Hz, dump ulang t=170/250/331/410/490).
- **Migrasi TIDAK dilewati**: datamigrator (pid 78) dan wrapper `com.apple.migrat` (pid 89) tetap berjalan -> `LastSystemVersion` di golden v4 tidak membuat datamigrator berhenti [observasi]. Alasan belum diketahui [dugaan: nilai/kunci/format plist salah, atau datamigrator memeriksa hal lain (mis. `.migrator`/build version di /var/mobile/Library/..., atau ByHost UUID tak terbaca)].
- **Temuan baru**: thread wrapper (pid 89) DAN thread utama SpringBoard (pid 42) sama-sama tertahan di `__LSCopyServerStore` <- `_LSContextInitClient` (XPC SINKRON ke **lsd / LaunchServices**, layanan com.apple.lsd.mapdb). Jadi yang menahan bukan bar/IOKit tapi **lsd tak menjawab atau tak jalan**. Perlu dicek: apakah lsd di-exec (`j2exec`), dumpnya (tambah `lsd` di daftar nama patch 4300), stderr-nya. Juga terlihat memorystatus 'killing_idle_process ... vm-pageshortage' t~334 dtk (RAM ketat) dan banyak daemon di-kill (xstat 0x9) menjelang akhir uji.
- Belum dikerjakan: telusuri lsd (exec/exit/dump/stderr), periksa kenapa migrasi tak dilewati.

## 2026-12-29 (sesi 11) AKAR 'migrasi tak dilewati' DITEMUKAN: accountsd memaksa migrasi
KOREKSI kesimpulan uji #18: lsd TIDAK mati. [observasi, dump `last_kmsg_pass18`] wrapper tertahan di `__LSCopyServerStore` pada t=170 dan 250, tetapi t=331 sudah lolos dan t=410/490 bekerja di `IXPlaceholder` (seperti #17); lsd hidup (membuka AppleKeyStore t~121). Lambat, bukan deadlock.
- [RE] datamigrator hanya membandingkan `LastSystemVersion` (domain `com.apple.migration`) dgn ProductBuildVersion, dan HANYA bila klien meminta `checkNecessity=YES`. Di iOS 12 CFPreferences memetakan CurrentHost + user tertentu ke plist biasa (`-[_CFXPreferences withSourceForIdentifier:...]` menolkan byHost), jadi berkas `ByHost/<UUID>` di v4 tak pernah dibaca; `com.apple.DataMigration.plist` = berkas DMContext, bukan versi.
- [observasi QEMU, kernel dl52334 + golden v4, `scripts/gdb/j2_dmpref.py`] `buildVersion` == `lastBuildVersionPref` (plist v4 terbaca BENAR) dan backboardd memanggil `_DMPerformMigration` dgn checkNecessity=1, namun `migrationpluginwrapper` tetap di-exec. Gejala HP tereproduksi di QEMU.
- [RE] pemanggil paksa: `-[ACDServer init]` (accountsd): `+[ACAccountMigrationLock isMigrationFinished]` membandingkan `LastMigrationSystemVersion` di domain **com.apple.accountsd** dgn build; bila tak cocok -> `DMPerformMigration("accountsd needs migration to finish")` = checkNecessity=NO. Kunci itu tak ada di v4. Panggilan paksa accountsd ini sendiri belum tertangkap langsung di gdb.
- Golden v5 (`scripts/mkgolden_v5.sh`): `com.apple.migration.plist` + `com.apple.accountsd.plist`, tanpa berkas v4 yg tak berguna.
- Patch 4300: dump penuh + `lsd`, `accountsd`, `installcoordinat`; dump ulang = SpringBoard, lsd, datamigrator, wrapper. Diuji terap pada salinan sumber, belum dibuild CI.
- Catatan: berkas `*.plist.XXXXXXX` 0 byte di Preferences normal (cfprefsd membuat berkas sementara lebih dulu).

## 2026-12-29 (sesi 11, lanjutan) golden v5 di QEMU: migrasi dilewati; SpringBoard tertahan lockdownd <- fairplayd
- Golden v5 final: 7588920 sektor (3885527040 B), sha256 1aeb5b69fcfe6b04bb99bd74c3f08668a2244e7bbc6c2dff14b41f24c0eee0a1 (`--slack-mb 485.9921875`). Kernel CI 52436963722 sukses tanpa Traceback -> `kernel-src/built/dl52436`.
- [observasi QEMU] v5: `migrationpluginwrapper` tak pernah di-exec, bar tak muncul. Perbaikan accountsd terbukti di QEMU. Layar tetap logo Apple.
- [observasi QEMU] jam guest berjalan ~4x jam nyata (t=1320 dtk pada ~6 mnt wall); log konsol 64 KB TIDAK melingkar: berhenti saat penuh.
- [observasi QEMU, dump 4300] urutan SpringBoard: t=420-1020 menunggu lsd (`LSEnumerateAndRegisterAllBundles` <- installd memindai semua app, CPU penuh); ~t=1320 selesai; t=1620 di `didFinishLaunching` -> `io_hideventsystem_open` ke backboardd (lewat); t>=2220 thread utama tertahan di `lockdown_copy_value(kLockdownXcodeDomainKey, kLockdownDeveloperStatusKey)`, tetap sama satu dump (300 dtk guest) kemudian.
- [observasi] lockdownd thread utama tertahan di start-nya: `bringup_stuff_ok` -> kode ter-obfuscate -> MIG id 1203 (mach_msg kirim+terima). fairplayd.H2 (pid 67) sudah `exit 0` dan tak pernah di-exec lagi.
- [dugaan, sedang diuji] tujuan MIG itu = layanan fairplayd (port masih terdaftar di launchd, tak ada yg menjawab). Golden v6 (`scripts/mkgolden_v6.sh`) = v5 + `disabled.plist` launchd untuk `com.apple.fairplayd.H2` supaya look_up gagal dan lockdownd lanjut.
- Alat baru: `scripts/gdb/j2_tdswitch.py` (alihkan dump ulang ke proses mana pun di QEMU berjalan + kosongkan log ramoops).
- Pack v18 `~/hp-ready/v18`: pack_h.bin md5 79a9192a5c197d6b1a9799bb80025cc9, loader md5 a72f1f3c179f93536c256cee707f05ed (kernel dl52436; `j2_halt=780 j2_wdt=840 j2_threaddump=300 j2_tdevery=230 j2_sepid=42`). Belum ditulis.

## 2026-12-29 HASIL UJI HP #19 (pack v18 + golden v5 di userdata p29, sha256 baca-balik COCOK)
[observasi, `last_kmsg_pass19.bin` 52002 B; TWRP kembali ~930 dtk; laporan user: tak ada bar, logo Apple tetap]
- **Migrasi dilewati di HP asli**: tak ada `migrationpluginwrapper` di dump, bar tak tampil. Perbaikan accountsd terbukti di HP. `j2halt: unmount selesai (volume bersih)`, tanpa panic.
- SpringBoard (pid 42) thread utama tertahan di `-[BKSSystemApplicationClient checkInAndWaitForDataMigration:]` pada t=300, 530, 760 (di QEMU titik ini terlewati). datamigrator menganggur; tak ada thread backboardd di dalam `_DMPerformMigrationIfNeeded` pada t=300. Satu thread backboardd menunggu mediaserverd (`vfbremote_getRemoteClient` -> `FigXPC_PingServerConnection`).
- t=326-328 memori menipis: ~28 proses di-jetsam termasuk lockdownd, installd, mediaserverd (pid 17). Di QEMU (RAM guest sama) tak ada jetsam.
- [dugaan] backboardd tak mengizinkan check-in karena rantai itu menunggu mediaserverd; belum terbukti (dump hanya 10 frame, backboardd tak ikut dump ulang).
### QEMU golden v6 (tanpa fairplayd.H2)
- lockdownd lolos dari MIG 1203; kini tertahan di semaphore (jalur libMobileGestalt, belum dipastikan). Layar tetap logo Apple s/d t=11400 (guest).
- SpringBoard thread utama macet di `routingSessionManagerRemote_ensureClientEstablished` -> ping mediaserverd, tak berubah t=9300..11400.
- mediaserverd macet di `-[CoreTelephonyClient getSubscriptionInfoWithError:]` (CommCenter sudah SIGSEGV) dan `WiFiManagerClientGetServerPort` (wifid).
- Berikut: v7 = v6 + `com.apple.CommCenter` dinonaktifkan (`J2_DISABLE="com.apple.fairplayd.H2 com.apple.CommCenter" scripts/mkgolden_v6.sh`), diuji di QEMU dulu. HP di TWRP, tidak diubah.
### QEMU golden v7 (v5 + disabled: fairplayd.H2, CommCenter) - `root-v7j.img` sha256 4e0019ebdaad5c7e6fe0a4eff1cde5b0610c02228f5fe8611a363712ef3e37ca, 7588920 sektor
- [observasi] tanpa CommCenter: thread utama mediaserverd lolos ke runloop; SpringBoard maju s/d AVFoundation, lalu menunggu mediaserverd <- `WiFiManagerClientGetServerPort` (wifid) <- MobileGestalt.
- [RE + observasi] libMobileGestalt (alamat MAC Wi-Fi): membaca `/chosen` `mac-address-wifi0`, lalu `sdio`/`wlan` `local-mac-address`, lalu MENUNGGU `IONetworkController`. lockdownd tertahan di situ. Perbaikan: `scripts/mkadt_j2.py` menambah `mac-address-wifi0` + `mac-address-bluetooth0` sintetis (ikut pack, bukan userdata).
- [observasi QEMU v7 + MAC] SpringBoard lolos semua titik macet lama, selesai start, memuat ikon app (`_applicationIconImageForBundleIdentifier`, t=2700), thread utama sudah di main queue/runloop. t=3300..5700: tertahan di `+[AVSystemController sharedAVSystemController]` (kunci) karena mediaserverd mati (`xstat=0x5` SIGTRAP) dan TIDAK dijalankan ulang. Layar masih logo Apple.
- [observasi] di log exec boot ini dan boot v5 tak ada satu label pun yg di-spawn dua kali, padahal mediaserverd/fairplayd.H2/CommCenter `KeepAlive=true` -> respawn launchd tidak jalan (sebab belum diketahui; sesi 6 mencatat pernah ada respawn). Ini mungkin membuat penonaktifan fairplayd/CommCenter tak lagi perlu bila diperbaiki.
- [RE + observasi] SpringBoard juga punya thread yg menunggu layanan IOKit `AppleDiagnosticDataAccessReadOnly` (properti `AppleDiagnosticDataSysCfg`) -> patch 4600 (kosong). Patch 4300: 20 frame, dump ulang SpringBoard/backboardd/mediaserverd/lockdownd. CI 52456302174 (berjalan).
- Pack v19 (`~/hp-ready/v19`, pack md5 8d6002abe85f46cd89fe66b61604b334, loader a72f1f3c179f93536c256cee707f05ed) = kernel dl52436 + ADT MAC; belum ditulis ke HP.
- Berikut: (1) kenapa launchd tak me-respawn; (2) sebab SIGTRAP mediaserverd; (3) uji kernel CI baru di QEMU. HP di TWRP (userdata=v5, cache/boot=v18).

### Penyebab launchd tak menghidupkan ulang layanan: `mach_timebase_info` ngawur (2026-12-29)
- [observasi] launchd memutuskan boleh spawn, lalu memasang timer jeda ±10 dtk. Tenggat yang sampai ke kernel `0x15f58c160a1` (1,5e12 detak); `mach_absolute_time` beberapa menit kemudian baru 2,6e10. Timer tak berbunyi selama diamati.
- [observasi] `rtclock_timebase_const` di memori kernel = 15625000/2349013365, seharusnya 1000/13 untuk 13 MHz.
- **Penyebab:** `timebase-frequency` di ADT kita u32, sedangkan `pe_identify_machine` membaca `*(unsigned long *)value` (8 byte) walau size 4. Empat byte nama properti berikutnya (`cloc`) menjadi 32 bit atas frekuensi. `rtclock_sec_divisor` dipotong ke 32 bit sehingga jam kernel sendiri tampak benar; yang salah hanya konversi di userland.
- **Perbaikan:** semua properti `*-frequency` di `scripts/mkadt_j2.py` kini u64 (commit 805cad9). Tanpa build kernel.
- [observasi, QEMU v7 + dl52436] timebase = 1000/13; `bluetoothd` di-spawn ulang 5x dalam ±220 dtk (sebelumnya selalu 1x).
- [dugaan] HP terkena bug yang sama (ADT 26 MHz juga u32); jadi pack v1..v19 semuanya memuat timer userland yang salah.
- Alat: `scripts/gdb/j2_launchdq.py` (keputusan spawn), `scripts/gdb/j2_ldtimer.py` (timer kevent launchd; hasil TIMER-THROTTLE bernama aneh = proses lain di VA sama, abaikan).
- Pack v20 (`~/hp-ready/v20`, pack md5 a7a85a4eec7179e8ca7f7f9e2b082787, loader a72f1f3c179f93536c256cee707f05ed) = dl52436 + MAC + timebase benar; belum ditulis ke HP.

### mediaserverd: sebab SIGTRAP ditemukan (2026-12-29, QEMU v7 + dl52436 + timebase benar)
- [observasi] mediaserverd (pid 17) lolos dari lsd/installd (t<3900), lalu SIGTRAP: `AudioSessionInfo::AddPropertyListener` -> `GetVirtualAudioPlugin()` gagal -> "ASSERTION FAILURE" -> `brk`. EXC jenis 13 sesudahnya = corpse notify dari crash yang sama.
- [observasi] **launchd menghidupkan mediaserverd lagi (pid 324)**; sebelum perbaikan timebase tak pernah.
- **Penyebab:** `/Library/Audio` (26 MB, berisi `Plug-Ins/HAL/VirtualAudio.plugin`) kita buang sendiri di stage6 (golden v3) demi ruang. Semua image v3..v7 kena.
- **Perbaikan:** `scripts/mkgolden_v8.sh` (stage10 = stage9 + `/Library/Audio` + `/Library/Wallpaper`; nonaktif: fairplayd.H2, CommCenter, bluetoothd). bluetoothd tanpa chip BT keluar-hidup terus, >35x dalam 380 dtk.
- [observasi] v7 berhenti diuji pada ~1150 dtk nyata, layar masih logo Apple. Uji v8 + kernel dl52456 (patch 4600) menyusul.
- Masih tak ada di image dibanding IPSW: PreferenceBundles, AccessibilityBundles, Setup.app, SharingViewService.app, sebagian besar LinguisticData, dll.
- Alat baru: `scripts/gdb/j2_exc.py` (rekam crash userland bersimbol), `scripts/qemu_view.py` (jendela layar QEMU).
- Pack v21 (`~/hp-ready/v21`, pack md5 7290493747528fd8fcf3fedb19608572, loader a72f1f3c179f93536c256cee707f05ed) = dl52456 + MAC + timebase; belum ditulis ke HP.
- `root-v8j.img`: 7588920 sektor, bebas 115300 blok, sha256 5658fddcb45ee32d22003ac4b2773a15d1ae2ac795482d62a4dc5b228bda6d78. Uji QEMU (dl52456) dimulai 13:14.
- [observasi] Uji QEMU v8 + dl52456 dihentikan ±1712 dtk nyata: tanpa crash, tetapi SpringBoard/mediaserverd masih menunggu lsd (`_LSContextInit`) di dump t=8051; titik crash lama BELUM tercapai -> perbaikan audio belum terbukti.
- [observasi] **HP ditulis (atas permintaan user): userdata = root-v8j.img (sha256 baca-balik COCOK), cache/boot = pack v21 (MD5 baca-balik COCOK).** Belum di-reboot. Log tulis `~/hp-logs/write_v8.log`.
- [observasi] Uji HP #20 dimulai: reboot 13:54:19 (v8 + v21, izin user). Log -> `~/hp-logs/last_kmsg_pass20.bin`.

### Uji HP #20 (v8 + v21; 2026-12-29 13:54..14:10) - SpringBoard maju jauh, terpotong batas waktu
- [observasi user] layar: logo Apple saja, tanpa bar. Kembali ke TWRP ±920 dtk. Volume bersih (atribut VH 0x80002100). Log `~/hp-logs/last_kmsg_pass20.bin` penuh (64 KB) di t≈530, jadi t=530..780 tak terekam.
- [observasi] SpringBoard lolos titik macet uji #19 (`checkInAndWaitForDataMigration`). Thread utama BERJALAN (state 4) di dalam `-[UIApplication _handleDelegateCallbacks...]` (didFinishLaunching): t=300 `-[ATConnection init]`, t=530 `-[SSScreenCapturer init]` (membuat jendela screenshot).
- [observasi] mediaserverd (pid 17) tidak tercatat keluar s/d t≈530. Respawn launchd berjalan juga di HP (pfd, misd, MobileGestaltHelper, ReportCrash).
- [observasi] memori menipis sejak t=339: ±30 proses idle di-jetsam; sisa 11-13 ribu halaman (4 KB) = ±45-50 MB.
- [dugaan] SpringBoard lambat, bukan macet; j2_halt=780 memotongnya.
- Pack/loader v22 (`~/hp-ready/v22`, pack md5 44f020b5b680f24287b9acd9b3b32652, loader 3797a5d39b8ccafc66f40911210acd4f) = v21 dgn j2_halt=2700 j2_wdt=2760 j2_threaddump=1500 j2_tdevery=900. Ditulis ke HP (cache+boot, MD5 baca-balik cocok); userdata tetap v8 (sudah terpakai satu boot). Belum di-reboot.
- [observasi] Uji HP #21 dimulai: reboot 14:12:51 (v8 + v22, izin user). Log -> `~/hp-logs/last_kmsg_pass21.bin`.

### TONGGAK: LAYAR "HELLO" iOS TAMPIL DI HP ASLI (uji #21, 2026-12-29)
- [observasi, foto user] reboot 14:12:51; dilaporkan tampil 14:17. SM-G532G menampilkan layar sambutan Setup iOS 12.5.8: "Hello", "Press home to open", tombol info, status bar "No Service", ikon baterai merah kosong. Warna dan teks normal.
- Ralat: entri/commit 58cade7 menyebut "home screen". Yang tampil adalah layar Setup, BUKAN home screen berisi ikon.
- Konfigurasi: userdata = golden v8, cache/boot = v22 (kernel dl52456 = CI 52456302174, timebase u64, MAC sintetis, j2_halt=2700).
- [dugaan] jauh lebih cepat dari uji #20 karena ini boot kedua di image yang sama (hasil pindai installd tersimpan).
- [observasi] `Applications/Setup.app` tak ada di image; tombol dan sentuh belum punya driver. Berikut: lewati Setup, lalu input.
- Log uji belum diambil saat entri ini ditulis (HP masih berjalan).
- [observasi] Log uji #21 diambil (HP kembali ke TWRP 14:59:59, ±2790 dtk; volume bersih). Terekam s/d t≈1564 dtk (log 64 KB penuh). Dalam rentang itu: tanpa panic; SpringBoard, backboardd, mediaserverd tidak tercatat keluar atau crash; 17 proses idle di-jetsam (123165 halaman 4 KB sisa terendah saat jetsam). t=1564..2700 tak terekam.

### Uji HP #21 (log) dan persiapan uji #22: tombol + sentuh + lewati Setup (2026-12-29)
- [observasi] Log #21 (`last_kmsg_pass21.bin`, 65570 B, terpotong 64 KB): tanpa panic; 17 proses idle dimatikan memorystatus (vnode-limit) sekitar t=1070-1100 dtk. HP kembali ke TWRP 14:59:59.
- [observasi, TWRP] Sentuh: I2C3 SDA/SCL = GPIO53/54 mode 1, AP_DMA kanal +0x300, VGP1 3,0 V (PMIC 0xa2c bit 1 = nyala, 0xa72 bit 6:4 = 6), chip code 0xe240. PMIC 0x200 = 0x2830 (MT6328), TOPSTATUS 0x220 = 0x46 saat tombol dilepas. Tombol: GPIO85 = Volume Up, GPIO86 = Home (pull-up, aktif rendah).
- Patch 4700 (`j2_input=1`): user client/queue/event IOHIDFamily-1090.270.6 (tipe 'HIDD', cek entitlement dilepas) + `J2HID.cpp` (dari `sweet`) + `J2Input.cpp` (polling 16 ms; satu jari). CI 52482776473 sukses; dua build sebelumnya gagal karena include (TargetConditionals.h, IOGraphicsTypes.h).
- Golden v9 = v8 + `com.apple.purplebuddy.plist` (SetupDone dll), sha256 1e5bfcc22ce054c728ac752492651983a4dfb8b9f9086ddf331d7b01fec390be, ditulis ke userdata (baca-balik cocok).
- Pack/loader v23 (`~/hp-ready/v23`, pack md5 a3ad5aa35fb7cd3246c92ce8712b9324, loader 4ab2ce18fbc8c2d0e4b015f75179b08c), j2_halt=1800 j2_wdt=1860, ditulis ke cache+boot (cocok). Uji #22 dimulai (reboot atas izin user); log -> `~/hp-logs/last_kmsg_pass22.bin`.
- BELUM terbukti: tombol, sentuh, dan apakah purplebuddy cukup melewati Setup.

### Disiapkan selama uji #22 (belum diuji di HP)
- [observasi] Log #21: `vnode: table is full, 1024 desired, 1024 numvnodes` mendahului tiap jetsam idle (alasan vnode-limit, bukan RAM). Perbaikan: `/defaults/kern.maxvnodes` = 6144 di `mkadt_j2.py` (dibaca `unix_startup.c` lewat PE_get_default; tak perlu build kernel). [dugaan] ikut mempercepat boot pertama.
- Sentuh: 5 jari (`J2Input.cpp`). Patch 4800: baterai PALSU 100% (`j2_battery=1`); tidak membaca s2mu005, jadi iOS tak tahu bila baterai asli habis.

### HASIL UJI HP #22 (v9 + v23, 16:02-16:35)
- [observasi] Layar masih "Hello" (purplebuddy SetupDone tak cukup), lalu putih kosong; user menekan semua tombol kecuali Power. Halt bersih, tanpa panic, log 60802 B (tidak terpotong).
- [observasi] **Tombol terbaca kernel**: Home dan Volume Down (Volume Up tak pernah tercatat; tombol fisiknya memang lemah). Tetapi `j2hid ... (0 clients)`: backboardd tak membuka layanan. Sebab: iOS 12 membukanya lewat plugin CF, properti `IOCFPlugInTypes` belum diterbitkan (sweet/iOS 16 tak perlu). Ralat dugaan: layar putih BUKAN akibat Home (event tak sampai ke iOS).
- [observasi] Sentuh: tulis I2C berhasil, baca 44 B timeout. Sebab: clock I2C 13,6 MHz (DT clock-frequency 0x3520 kHz), TIMING lama = ~13 kHz -> ~30 ms > batas 10 ms. Bacaan rev/fw 0x0101 tak dapat dipercaya.
- [observasi] t=777 dtk: halaman tersedia turun ke ~21 rb lalu ~10,6 rb (vm-pageshortage); mediaserverd ikut dibunuh 3x. RAM memang masalah nyata pada boot pertama.
- Perbaikan (belum diuji): `IOCFPlugInTypes`; TIMING 340 kHz; baca <= 8 B lewat FIFO; cek kode chip 0xe240; jatuh ke FIFO satu jari bila DMA salah; GPIO85/86 mode 0.
- RE SpringBoard iOS 12, mode Setup bila: `BYSetupAssistantNeedsToRun` (mati total dgn `ForceNoBuddy` di com.apple.purplebuddy, dicek paling awal), perangkat belum teraktivasi ("bricked"), atau migrasi.
- RE aktivasi: mobileactivationd menerima boot-arg `enable-hactivation-ma=1` hanya bila `os_variant_allows_internal_security_policies`; bendera dasarnya = commpage DEV_FIRM = `PE_i_can_has_debugger` = `/chosen/debug-enabled` (kita: 1). [dugaan kuat, belum diuji] cukup boot-arg itu.
- Rencana uji #23: userdata tetap v9 (sudah boot sekali, mestinya cepat), hanya boot/cache baru. Golden v10 (`ForceNoBuddy`) = cadangan bila Setup masih muncul.
- Pack/loader v24 (`~/hp-ready/v24`, kernel dl52492 = CI 52492694402, pack md5 4b56d314ce72ed3cd6886de1cd3cc513, loader d871970ef1c1986dd3bd129fe5a0c1fc) ditulis ke cache+boot (cocok). Uji #23 dimulai 17:07 (izin user), userdata v9 (boot kedua). Log -> `~/hp-logs/last_kmsg_pass23.bin`.

### HASIL UJI HP #23 (v9 + v24, 17:07-17:17): **SENTUH JALAN DI iOS** (TONGGAK)
- [observasi, foto user] Mengetuk (i) di layar Hello membuka halaman "Regulatory". Log: backboardd membuka J2HIDButtons dan J2HIDTouch (`open ... -> 1`), kode chip 0xe240, fw 4, data 0x13, koordinat wajar. Baca DMA masih gagal -> FIFO, satu jari.
- [observasi] Boot kedua v9: Hello tampil dalam < 10 menit. Masih layar Setup; baterai masih merah kosong (baterai palsu terdaftar tetapi iOS tak memakainya; `PM notification timeout (powerd)` berulang = powerd macet). Vnode tak pernah penuh lagi.
- [observasi] HP restart di t=575 dtk krn PANIC, bukan batas waktu: `PMRD: System Sleep` -> `IOPlatformExpert::sleepKernel+0x354` (NULL; tak ada IOCPU).
- [observasi] Tekanan Home tak tercatat (v24 mengubah GPIO86 ke mode 0; di v23 mode 1 terbaca). User menekan Home tepat sebelum restart, jadi belum pasti sebabnya.
- [observasi] Sangat lambat: vsync 10 Hz, 1 inti CPU, RAM tinggal ~10,6 rb halaman di t=125 dtk (jetsam massal), mediaserverd SIGABRT berulang.
- [observasi, TWRP /proc/iomem] RAM: 0x80000000-0x9f5bffff juga RAM biasa (tak kita pakai); ATF 0x9f5c0000+; lubang 0x78000000-0x7fffffff.
- Patch 4900 (belum diuji): RAM s/d 0x9effffff (+496 MB; lubang tak dilepas dan tidak pa_valid; halaman dikunci 4 KB; `kern.secluded_mem_mb`=0), sistem tak pernah tidur. Juga: vsync 30 Hz, GPIO86 dibiarkan, reset AP_DMA saat init. Loader/ADT MEM_SIZE baru WAJIB dgn kernel >= 4900.
- Patch 5000 (SMP, atas permintaan user; belum diuji): `J2CPU.cpp` mendaftarkan 4 inti A53 dan menyalakannya lewat PSCI CPU_ON (0xC4000003, cadangan 0x84000003), IPI = SGI 1 GICv2, pintu masuk `j2_secondary_entry` di start.s. Aktif hanya dgn `cpus=2..4`; `cpus=1` = perilaku lama. Inti yang gagal hanya dicatat (`j2cpu:`). [observasi, TWRP] Linux di HP ini memakai PSCI v0.1 lewat SMC dan keempat inti menyala (MPIDR 0x80000000-3).

### Catatan tindakan 2026-12-29 (pelengkap; permintaan user: SEMUA tindakan harus tercatat)
- 14:51 Unduh (izin user): `git clone --depth 1 --branch IOHIDFamily-1090.270.6` dari apple-oss-distributions ke `../research/iohid-1090` (di luar git). Berkas yang dipakai disalin ke `ci/xnu4903/files/hid/`, dgn include diubah ke lokal, `<math.h>` dan `<TargetConditionals.h>` dibuang.
- Device tree stok dibongkar dari `bahan/stock-boot-recovery/boot.img` (5 DTB, rev00-04) ke /tmp; fakta yang dipakai sudah ada di entri uji #22/#23 dan `TOUCH-DESIGN.md`.
- Pembacaan dari TWRP (hanya baca): `/sys/devices/virtual/misc/mtgpio/pin`, `pmic_access` (0x200, 0x220, 0xa2c, 0xa72), `/sys/class/regulator`, `/proc/iomem`, `/proc/cpufreq`, `dmesg`.
- CI: 52477189742 (dibatalkan), 52477692943 (gagal: TargetConditionals.h), 52480261932 (gagal: IOGraphicsTypes.h), 52482776473 (sukses, v23), 52488976366 (dibatalkan, digantikan), 52492694402 (sukses, v24), 52499946341 (patch 4900, untuk uji #24), 52500978354 (patch 5000 SMP, untuk uji #25).
- Tulis HP: 15:11-15:37 userdata = golden v9 (izin user, sha256 cocok); 16:00 v23; 17:05 v24 (cache+boot, MD5 cocok). Reboot (izin user tiap kali): 16:02:13 (#22), 17:07:14 (#23).
- 16:40 Golden v10 dibuat (sha256 10957d6ca8f8a776b08025eabf86112dad2d476441adc9ca01774a9a9a5cb247), BELUM ditulis.
- 17:19 Mulai menyalin userdata HP (p29, 3706 MiB, hanya baca) ke `~/hp-logs/userdata_after23.img` untuk membaca laporan crash (di luar git).
- 17:28 User memberi izin uji #24 (tulis boot/cache + reboot) begitu kernel 52499946341 siap.

### Analisis salinan userdata sesudah uji #23 (2026-12-29 17:34-17:40; hanya baca)
Sumber: `~/hp-logs/userdata_after23.img` (salinan selesai 17:34), diekstrak ke `~/hp-logs/after23-var/` (di luar git). Catatan: log iOS uji #23 hilang (panic, tak ter-sync), jadi yang terbaca terutama dari uji #22.
- [observasi] mobileactivationd.log: `internal_build: true`, `should_hactivate: false`, `Activation State: Unactivated` (uji #22, sebelum boot-arg). Syarat boot-arg `enable-hactivation-ma=1` terpenuhi; efeknya belum terbukti.
- [observasi] `com.apple.purplebuddy.plist` terbaca iOS (iOS menambah `lastPrepareLaunchSentinel`); `IconState.plist` sudah terisi (home screen sudah disusun di belakang layar Setup).
- [observasi] JetsamEvent: **mediaserverd 662 MB** dari total 788 MB (SpringBoard 14 MB, backboardd 5 MB). Inilah pemicu jetsam massal. mediaserverd juga SIGABRT (exception ObjC/C++ tak tertangkap di NSOperationQueue); isi exception belum diketahui.
- [observasi] ~150 stackshot watchdog (300-540 KB) `X timed out connecting to identityservicesd` dari 17 layanan (mediaserverd, callservicesd, locationd, wifid, SpringBoard, ...): identityservicesd hidup tetapi tak menjawab.
- [observasi] Pemakai CPU terbesar pada satu stackshot: logd 110 dtk, kernel_task 83, mediaserverd 47, SpringBoard 33, launchd 32, installd 29, ReportCrash 17.
- [dugaan] Kandidat golden v11: `ForceNoBuddy` + nonaktifkan identityservicesd (seperti CommCenter/bluetoothd/fairplayd) agar klien gagal cepat, bukan menunggu. Kebocoran mediaserverd dicari terpisah.
- 17:43 CI 52500978354 (SMP) GAGAL: `DSB_SY` tak dikenal di `pexpert/arm/pe_identify_machine.c`; diganti `dsb sy` inline, dibangun ulang.
- 17:40 `scripts/mkgolden_v11.sh` ditulis (v10 + identityservicesd nonaktif), image sedang dibuat; BELUM ditulis ke HP.
- 17:45 Golden v11 selesai (sha256 d66c1c011c75737bed3c625595fa95b02238f4183138ec140dfee24e683ff476), BELUM ditulis. CI 52499946341 sukses (kernel dl52499, unduhan selesai 17:50). CI SMP diulang: 52503751277.
- Pack/loader v25 (`~/hp-ready/v25`, pack md5 ac16a48042a2d76f6fdc71ed0c1cacd8, loader ae0dc0345be46ce9d7564cf50d11e424; RAM 1456 MB, cpus=1) ditulis ke cache+boot (baca-balik cocok).
- **Uji HP #24 dimulai: reboot 17:52:11** (izin user 17:28), userdata tetap v9. Log -> `~/hp-logs/last_kmsg_pass24.bin`. Dicari: boot dgn RAM +496 MB, 30 Hz, tanpa panic tidur, Home terbaca, efek boot-arg aktivasi, sisa RAM.
- [observasi, laporan user 18:10] Uji #24: HP sampai ke layar Hello dgn RAM 1456 MB (patch 4900 jalan di HP asli); pergantian bahasa Hello terasa jauh lebih mulus (30 Hz). Masih layar Setup; tombol Home tak bereaksi (sebab menunggu log: event tak terbaca, atau sampai ke iOS tetapi Setup.app tak ada).
- [observasi] Uji #24 pada 18:12 (menit ke-20): HP masih hidup, melewati titik panic uji #23 (t=575 dtk). User menekan Home, Volume Down, Volume Up, lalu mengetuk (i).
- 18:11 CI 52503751277 (SMP, patch 5000) SUKSES; kernel -> `kernel-src/built/dl52503`.
- Paket uji #25 disiapkan di `~/hp-ready/v26` (belum ditulis): `cpus=4 j2_vsync_hz=60` (60 Hz atas permintaan user). Cmdline 254 dari maks 255 byte: argumen baru berikutnya harus menggantikan yang lama.
- 18:18 Paket v26 jadi (`~/hp-ready/v26`, pack md5 795d7374c776c307376efb545371f6a5, loader e992d4d7cc99465142ad3101725dbdc9), belum ditulis.
- 18:19 User memberi izin: tulis golden v11 ke userdata (p29, sha256 d66c1c01...f476), tulis paket boot/cache, reboot uji #25.
- 18:21 Permintaan user (durasi uji lebih pendek): kombinasi **tahan Home + Volume Down ~4 dtk = akhiri uji** (unmount bersih, WDT berhenti ditendang, kembali ke TWRP); patch 3300/3700 + `J2Input.cpp`. Batas 30 menit dipertahankan utk boot pertama v11 (uji #22: Hello baru muncul menit ke-19).

### HASIL UJI HP #24 (iOS v9 + kernel v25, 17:52-18:24): RAM, 30 Hz, anti-tidur, dan TOMBOL terbukti
- [observasi] Berjalan penuh sampai j2_halt (t=1800 dtk), tanpa panic. Kembali ke TWRP 18:24:17. Log 65570 B (penuh 64 KB; baris `unmount selesai` tak terekam karena log penuh atau belum sampai).
- [observasi] RAM: 331568 halaman bebas (1295 MB) vs 207187 (809 MB) di uji #21. **Tak ada satu pun jetsam** dalam rentang log (uji #22/#23: puluhan).
- [observasi] **Tombol sampai ke iOS** (`1 clients`): Home 48x, Volume Up 5x, Volume Down 10x. Volume Up kini terbaca (GPIO85 mode 0). Home tak berefek di layar Hello [dugaan: tugasnya membuka Setup.app, yang tak ada di image].
- [observasi] Sentuh: DMA masih gagal, FIFO satu jari berfungsi. Masih layar Setup; status aktivasi uji #24 TIDAK terbaca (pencarian di HP terlalu lambat, dihentikan 18:29).
- 18:22 Keputusan user: uji #25 memakai iOS v11 + kernel **v26** (4 inti, 60 Hz), bukan menunggu v27. CI 52509756128 (v27: tombol akhiri uji) tetap jalan utk uji berikutnya.
- 18:30 Mulai menulis golden v11 ke userdata p29 (izin user; sha256 image dicek ulang cocok). Log: `~/hp-logs/write_v11.log`.
- 18:53 Golden v11 selesai ditulis ke userdata (sha256 baca-balik cocok). Kernel v26 ditulis ke cache+boot (MD5 cocok).
- **Uji HP #25 dimulai: reboot 18:53:46** (izin user 18:19), iOS v11 (boot pertama) + kernel v26 (`cpus=4 j2_vsync_hz=60`). Log -> `~/hp-logs/last_kmsg_pass25.bin`; perkiraan kembali ke TWRP 19:25. Dicari: `j2cpu: inti N HIDUP`, Setup terlewati (ForceNoBuddy / aktivasi), home screen.
- [observasi, laporan user] Uji #25: 18:54 logo Samsung; 18:55:56 logo Apple tanpa bar (2 mnt 10 dtk sesudah reboot) = kernel SMP boot sampai backboardd. Jumlah inti hidup: menunggu log.
- 19:0x Kernel v27 (CI 52509756128, dl52509) dikemas ke `~/hp-ready/v27` (de90a8aa036855baea3b70b6095fe846 pack, e992d4d7cc99465142ad3101725dbdc9 loader), belum ditulis.
- [observasi, laporan user ~19:09] Uji #25 menit ke-16: masih logo Apple.

### HASIL UJI HP #25 (iOS v11 + kernel v26, 18:53-19:26): SMP GAGAL, tertahan di logo Apple
- [observasi] `j2cpu: inti 1 TIDAK menyala (kr 0 psci 0 init 0, 3000 ms)`, `1 dari 4 inti jalan`: PSCI CPU_ON menjawab sukses tetapi inti 1 tak pernah mencapai `J2CPU::initCPU`. RALAT: pernyataan "4 inti stabil" saat uji berjalan SALAH (disimpulkan tanpa log).
- [observasi] 408x `cpu_signal failed in DebuggerXCallEnter` (tiap stackshot menunggu inti yang tak ada); hanya 2 swap layar (uji lain >= 24). Tanpa panic; jetsam hanya batas per-proses (callservicesd 16 MB, 5x).
- [observasi] mediaserverd keluar 1x dgn xstat=0x100 (bukan SIGABRT berulang seperti #23) dan tanpa jetsam karena memori.
- [dugaan] Penyebab tertahan di logo: keadaan "4 inti dijanjikan, 1 jalan". Peran golden v11 (identityservicesd nonaktif) dan 60 Hz BELUM bisa dipisahkan.
- Paket v28 = kernel dl52509 (tombol akhiri uji: tahan Home + Volume Down) + `cpus=1`, 30 Hz; ditulis ke cache+boot untuk uji #26. userdata tetap v11.
- Berikut utk SMP: penanda tahap (breadcrumb) di jalur inti sekunder + AFFINITY_INFO, diuji dgn run pendek.
- **Uji HP #26 dimulai: reboot 19:42:58** (izin user), iOS v11 (boot kedua) + kernel v28 (cpus=1, 30 Hz). Log -> `~/hp-logs/last_kmsg_pass26.bin`.
- 19:44 Patch 5100 (pelacak SMP): inti sekunder menulis tahap 1-9 / 0xee / 0xbad ke `j2_smp_mark`, vektor awal mencatat ESR/ELR/FAR, dan `j2cpu:` mencetaknya + AFFINITY_INFO bila inti gagal. Dugaan `arm_replace_identity_map` (peta V=P dipersempit) DIGUGURKAN: hanya aktif di KERNEL_INTEGRITY_KTRR. Rencana: run pendek `cpus=4`, akhiri dgn tombol.

### *** TONGGAK: HOME SCREEN iOS 12.5.8 DI HP ASLI (uji #26, 2026-12-29 ~20:08) ***
- [observasi, foto user] SM-G532G menampilkan layar kunci lalu home screen SpringBoard: ikon Photos, Clock, Wallet, Settings; dock Phone, Safari, Messages; 2 halaman, bisa digeser kiri/kanan. Status bar: No Service, 4:25 PM (= t~25 mnt), baterai masih merah.
- Konfigurasi: iOS golden v11 (ForceNoBuddy, identityservicesd nonaktif, SetupDone) + kernel v28 (dl52509, cpus=1, 30 Hz, RAM 1456 MB, `enable-hactivation-ma=1`, sentuh FIFO 1 jari).
- [observasi, laporan user] 19:45 logo Apple; masih logo sampai 20:05; layar kunci muncul TEPAT saat user menekan Home + Volume Down (tak sampai 4 dtk, uji tidak berakhir).
- RALAT: kesimpulan "v11 penyebab macet" SALAH. [dugaan] SpringBoard sudah siap, tetapi layar masih bingkai logo terakhir dan baru digambar saat dibangunkan tombol. Mungkin berlaku juga utk uji #25.
- 20:12 User: mengetuk Settings -> memuat, lalu kembali ke layar KUNCI (dugaan: SpringBoard restart). 20:15:04 HP kembali ke TWRP (batas 30 mnt). Log 65570 B, terpotong di t~1502 dtk (saat Settings dibuka tak terekam).
- [observasi, log #26] **iOS siap pada t~181 dtk (3 menit)**: SpringBoard selesai menyiapkan layar, lalu diam sampai t~1442 dtk saat user menekan tombol -> `swap 5` seketika. Logo Apple 21 menit = bingkai lama; layar iOS "tidur" (sel 12 kita abaikan). Berlaku jg utk uji lama yg "lama di logo". PETUNJUK: +-3 menit sesudah logo, tekan Home.
- [observasi, log #26] Tanpa panic; jetsam hanya batas per-proses: callservicesd (5x), sharingd (2x, batas 14); mediaserverd dibunuh 1x (xstat=0x9).
- Kernel berikut (v29): Home otomatis bila gambar diam 25 dtk sesudah t=150 dtk (maks 8x, berhenti bila layar berubah atau tombol dipakai); `j2_halt=14400 j2_wdt=14460` (4 jam; akhiri dgn Home + Volume Down 4 dtk).
- CI 52523293047 (pelacak SMP) SUKSES. 20:15 mulai menyalin userdata ke `~/hp-logs/userdata_after26.img` (hanya baca) utk laporan crash Settings/SpringBoard.
- 20:18 Salinan userdata_after26 putus di 1,05 GB (USB sesaat; HP tetap di TWRP), dilanjutkan per 128 MiB dgn pengulangan.

### Analisis userdata sesudah uji #26 (20:35-20:40; salinan lengkap 3886022656 B, hanya baca)
- [observasi] **Aktivasi beres**: mobileactivationd `should_hactivate: true`, `Hactivation is enabled ...`, `Activation State: Activated` (boot-arg `enable-hactivation-ma=1`).
- [observasi] SpringBoard (pid 41) dan backboardd (pid 45) TIDAK pernah restart s/d 16:28:22 waktu iOS; tak ada laporan crash Settings. RALAT: dugaan "SpringBoard restart saat Settings dibuka" tak didukung. [dugaan] layar terkunci otomatis karena Settings lama terbuka.
- [observasi] Menonaktifkan identityservicesd TIDAK menghilangkan `timed out connecting to identityservicesd` (~96 stackshot); dugaan "klien gagal cepat" SALAH. imagent dan rapportd membengkak ~90-100 MB; mediaserverd kini ~10 MB (dari 662 MB), sebabnya belum jelas.
- [observasi] `PreferenceBundles` (77 MB) tidak ada di image; ruang bebas image ~450 MB. Kandidat golden v12: kembalikan PreferenceBundles.
- 20:41 User memberi izin: reboot uji #27 (4 inti, singkat), tulis golden v12 ke userdata (menimpa v11), reboot uji #28 (cpus=1).
- 20:42-20:58 Pekerjaan terputus: laptop restart; HP tak tersentuh (tetap TWRP, iOS v11 + kernel v28). 21:27 dilanjutkan.
- CI 52528715811 (kernel v29) SUKSES. 21:29 Golden v12 selesai (`scripts/mkgolden_v12.sh`, J2_SLACK=386.0546875): v11 + PreferenceBundles (79 bundel, 395 berkas decmpfs dibongkar, semua program ada: 59 di berkas + 17 di shared cache), sha256 394ac60d909eb43f3a57e9404e0f855f994beae6705b3204965edd451ac586e5. BELUM ditulis.
- 21:45 Kernel v29 (dl52528) dikemas dua varian: `~/hp-ready/v29smp` (cpus=4, j2_halt=240 j2_wdt=300) dan `~/hp-ready/v29` (cpus=1, 4 jam).
- **Uji HP #27 dimulai: reboot 21:46:00** (izin user 20:41), iOS v11 + kernel v29smp, batas 5 menit; tujuan: tahap inti 1 (`j2cpu: ... tahap`). Log -> `~/hp-logs/last_kmsg_pass27.bin`.

### HASIL UJI HP #27 (iOS v11 + kernel v29smp, 21:46-21:51): akar masalah SMP ditemukan
- [observasi] `inti 1 tahap 0x0 EL 0x0`: inti 1 tak menjalankan satu instruksi pun di `j2_secondary_entry`. `AFFINITY_INFO 2` (SMC64 dan SMC32) = ON_PENDING: ATF menerima CPU_ON tetapi inti belum bertenaga.
- [dugaan kuat] Di MT6735/MT6737, sesudah PSCI CPU_ON kernel harus menyalakan daya inti sendiri lewat SPM (MTCMOS, `spm_mtcmos_ctrl_cpuN` di kernel vendor). Berikut: ambil urutan register SPM.
- [observasi] j2_halt=240 bekerja: volume bersih, HP kembali 21:51:25. Home otomatis menekan 3x (t=150, 182, 219) tetapi `layar bangun` tak tercatat (keadaan 1 dari 4 inti; perlu dilihat lagi di uji #28).
- 21:52 Mulai menulis golden v12 ke userdata p29 (izin user 20:41; sha256 394ac60d...86e5 dicek ulang cocok).
- 21:55 Perbaikan SMP (`J2CPU.cpp`): sesudah CPU_ON, nyalakan daya inti lewat SPM 0x10006000 (urutan `spm_mtcmos_ctrl_cpuN` kernel vendor MT6735; PWR_CON 0x218/0x21c/0x220, L1_PDN 0x264/0x26c/0x274, PWR_STATUS 0x60c/0x610 bit 12/11/10, kunci 0xb16<<16|1). Alamat SPM cocok dgn device tree HP (`sleep@10006000`). Sumber dibaca: github nasreirma/android_kernel_zte_blade_a610 `drivers/misc/mediatek/base/power/mt6735/mt_spm_mtcmos.c`. Belum diuji.
- Golden v12 selesai ditulis (sha256 baca-balik cocok). Kernel v29 (cpus=1, Home otomatis, 4 jam) ditulis ke cache+boot (MD5 cocok).
- **Uji HP #28 dimulai: reboot 22:18:36** (izin user 20:41), iOS v12 (boot pertama) + kernel v29. Log -> `~/hp-logs/last_kmsg_pass28.bin`. Diakhiri user dgn Home + Volume Down 4 dtk.

### HASIL UJI HP #28 (iOS v12 + kernel v29, 22:18:36-22:19:41): GAGAL di awal, direset WDT
- [observasi] Log berhenti (7776 B, tanpa panic) saat menulis jurnal HFS 8 MB (boot pertama image baru); `j2hb[1]` tak pernah tercetak. HP kembali ke TWRP ~65 dtk sesudah reboot.
- [observasi] Pada boot pertama terdahulu `j2hb[1]` baru muncul di t=27487 ms (#22) dan 26043 ms (#25): selama penulisan jurnal thread penendang WDT tertahan. Batas WDT ~31 dtk, jadi boot pertama selama ini lolos tipis.
- [observasi] Driver eMMC punya penendang WDT tiap 64 sektor, tetapi hanya aktif dgn `j2_emmc_wdt=1`, yang tak pernah dipasang. [dugaan kuat] itu sebab #28, dan mungkin juga reset dini uji #6 (pola log sama).
- Perbaikan tanpa build: `j2_emmc_wdt=1` menggantikan `j2_exittrace=1` (batas cmdline 255 B). Paket v30 = kernel dl52528 + boot-arg ini, ditulis ke cache+boot. userdata tetap golden v12.
- **Uji HP #29 dimulai: reboot 23:07:07** (izin user), iOS v12 + kernel v30 (`j2_emmc_wdt=1`). Log -> `~/hp-logs/last_kmsg_pass29.bin`.
- 00:24 (30 Des) Uji #29 menit ke-77: [observasi user] layar masih logo Apple. [observasi] HP belum kembali ke TWRP, tak ada perangkat USB baru sejak 23:07:08. [dugaan] kernel masih hidup (bila penendang WDT berhenti, HP mestinya direset ~31 dtk); belum bisa dibedakan antara layar tidur (seperti #26) dan iOS yang macet. Belum ada tindakan ke HP; user disarankan tekan Home sekali, lalu Home + Volume Down 4 dtk. Batas otomatis ~03:07.
- CI 52546247517 (SMP dgn penyalaan daya inti lewat SPM) SUKSES; belum diunduh/dikemas/diuji.
- 00:35 (30 Des) Uji #29, laporan user: tekan Home sekali saat logo diam -> langsung lock screen, lalu iOS bisa dipakai (iOS v12 + kernel v30 berhasil boot; `j2_emmc_wdt=1` melewati titik gagal #28). Bisa masuk mode tambah widget dan multitask. Belum beres: geser belum mulus; baterai UI tak sesuai; Settings, Telepon, Photos, browser, Messages -> layar hitam dgn lingkaran loading -> lock screen; tombol volume belum mengatur suara.
- [observasi] Home otomatis tidak membangunkan layar di #29 (user harus menekan sendiri).
- [dugaan] lingkaran loading di layar hitam = respring (SpringBoard/backboardd restart). Log #26 menunjukkan pid SpringBoard 41 dan backboardd 45 tetap di semua laporan Jetsam (terakhir 16:28:22 waktu iOS), jadi untuk #26 tak terbukti; perlu log + laporan crash #29.
- [observasi, data #26] 21 laporan Jetsam, semuanya `per-process-limit` pada daemon (callservicesd 15x, sharingd 5x, wifid 1x) dgn RAM bebas 315-658 MB: bukan kehabisan RAM, dan tak ada aplikasi yang tercatat dimatikan.
- [dugaan] volume: tombol sudah sampai ke iOS (#24), tetapi belum ada driver audio.
- 00:35 HP belum di TWRP. Rencana: user membuka Settings sekali lagi lalu Home + Volume Down 4 dtk; log -> `last_kmsg_pass29.bin`, lalu salin userdata (hanya baca).

### HASIL UJI HP #29 (iOS v12 + kernel v30, 23:07:07-00:39:15)
- [observasi] Diakhiri user dgn Home + Volume Down ±4 dtk; HP kembali ke TWRP 00:39:15. Log 65570 B penuh di t≈4,7 rb dtk (saat user menekan Home), jadi pesan aplikasi terpental, `akhiri uji` dan unmount TIDAK terekam.
- [observasi] SpringBoard baru membuka layar sesudah t=809 dtk (~14 mnt; #26: ~181 dtk). `j2hb[1]` t=29254 ms: jeda tulis jurnal boot pertama. [dugaan] lambat karena boot pertama image v12.
- [observasi] Home otomatis habis 8x pada t=150-337 dtk, sebelum SpringBoard siap. `layar bangun` tercatat sesudahnya, tetapi itu hanya berarti gambar berubah. [dugaan] layar lalu tidur lagi sampai user menekan Home. RALAT catatan 00:35. Perbaikan berikut: hitung Home otomatis sejak SpringBoard membuka layar, bukan sejak t=150.
- [observasi] callservicesd dan sharingd terus dimatikan karena batas memori per proses; RAM tersedia turun ke ~460 MB pada t=4658 dtk.
- 00:39 Mulai menyalin userdata p29 ke `~/hp-logs/userdata_after29.img` (hanya baca, per 128 MiB) utk laporan crash.
- 00:43 Kernel berikut (v31): (a) Home otomatis dihitung sejak SpringBoard membuka layar (`j2_sb_ready`); (b) patch 5200: 40 KB pertama log tetap, sisa ±24 KB melingkar supaya akhir uji terekam; urutkan dgn `scripts/hp/unroll_kmsg.py`. Patch log diuji di laptop (simulasi berbagai panjang log, urutan benar); belum diuji di HP.
- 00:43 CI 52577520547 (kernel v31) dimulai. Kernel SMP dl52546 dikemas ke `~/hp-ready/v30smp` (cpus=4, j2_halt=240, j2_wdt=300; pack 5081f8fe..., loader 4444f2c7...), BELUM ditulis ke HP. `bootargs.h` dikembalikan (cpus=1, 4 jam).
- 00:57 Salinan userdata sesudah #29 lengkap (3886022656 B). 00:58:57 kernel SMP `v30smp` ditulis ke cache+boot (izin user), baca-balik MD5 cocok.
- **Uji HP #30: reboot 00:59:08** (izin user), iOS v12 + `v30smp` (cpus=4, batas 4 menit). Kembali ke TWRP 01:04:25.

### SEBAB APLIKASI TERPENTAL (data #29)
- [observasi] 3 laporan crash `backboardd` (17:18:55, 17:19:48, 17:23:30 waktu iOS), tumpukan identik: SIGSEGV alamat 0 di QuartzCore+0x30648.
- [observasi, disassembly] fungsi 0x1852f8680 memanggil `MTLCreateSystemDefaultDevice`; bila NULL hasilnya NULL, dan 0x1852f8648 memakainya tanpa cek. [kesimpulan] tak ada driver GPU -> perender Metal NULL -> backboardd mati -> SpringBoard ikut restart (lingkaran loading) -> lock screen. RALAT: bukan identityservicesd, bukan RAM.
- Tambalan: `ldr x0,[x0]` -> `b 0x1852f865c` + hash halaman cache (`scripts/patch_dsc_nogpu.py`; di HP: `scripts/hp/hp_patch_dsc.sh`, dua blok 4 KiB di p29). Baru diperiksa baca-saja di HP, BELUM ditulis. Isi layar yang butuh Metal mungkin tetap tak tergambar.

### HASIL UJI HP #30: SMP BERHASIL, 4 inti
- [observasi] `j2cpu: 4 dari 4 inti jalan` (tiap inti 5 ms, daya SPM 0x32 -> 0x4d). SpringBoard membuka layar t~133-163 dtk (#26 1 inti: ~181 dtk). Home otomatis ke-1 (t=150) membangunkan layar; user melihat home screen.
- [observasi user] HP terasa sangat panas. [observasi TWRP 01:04:25] CPU 57,1 C, PMIC 54,1 C, baterai 35,2 C; suhu puncak saat iOS berjalan tak terekam. Belum ada pengatur suhu: uji 4 inti harus singkat.
- 01:07:55 (izin user) Tambalan QuartzCore ditulis ke userdata p29: blok 4 KiB 90547 (kode) dan 378128 (hash), baca-balik COCOK. Blok asli di `~/hp-logs/dsc-asli/`. iOS di HP kini = v12 + tambalan ini.
- CI 52577520547 (kernel v31) SUKSES. Paket `~/hp-ready/v31smp` (dl52577, cpus=4, 30 Hz, j2_halt=300, j2_wdt=360) ditulis ke cache+boot, baca-balik MD5 cocok. Sebelum reboot: CPU 44,9 C, baterai 35,0 C.
- **Uji HP #31 dimulai: reboot 01:10:28** (izin user). Tujuan: apakah Settings/Photos/Messages terbuka tanpa backboardd crash; Home otomatis baru; log melingkar. Log -> `~/hp-logs/last_kmsg_pass31.bin`.

### HASIL UJI HP #31 (iOS v12 + tambalan QuartzCore, kernel v31, 4 inti, 01:10:28-01:16:37)
- [observasi user] **Settings dan Messages terbuka.** Settings membeku saat hendak digulir. Photos terpental ke home screen (bukan lock screen).
- [observasi] `backboardd` hanya membuka layar saat boot, tak terlihat restart; lingkaran loading + lock screen seperti di #29 tak dilaporkan lagi. 4 dari 4 inti jalan, tanpa panic. Uji berakhir lewat `j2halt` pada t=300 dtk (sync selesai, semua tugas dibekukan).
- [observasi] Log melingkar (patch 5200) bekerja: akhir uji terekam. Home otomatis tak terpakai karena tombol Home ditekan user lebih dulu, jadi perbaikannya belum teruji.
- [observasi TWRP 01:16:37] CPU 57,7 C, baterai 36,4 C.
- [belum diketahui] sebab Settings membeku dan Photos terpental. MobileSlideShow sempat membuka IOSurface dan keystore sebelum keluar.
- 01:18 `scripts/hp/hp_sync_userdata.py` (baru): perbarui salinan p29 dgn mengambil hanya potongan 4 MiB yang berubah (hanya baca) -> `~/hp-logs/userdata_after31.img`; sedang berjalan.

### PENYIMPANAN iOS PENUH (salinan p29 sesudah uji #31)
- [observasi] Volume iOS: sisa 6 blok (24 KB) sesudah #29, **0 blok sesudah #31**. Dibanding golden v12 isi bertambah 369 MB; 341 MB di antaranya log: `/private/var/db/diagnostics` (tracev3), `/private/var/db/uuidtext` (cache simbol 50 MB), CrashReporter (31 MB).
- [observasi] Tak ada laporan crash baru dari #30/#31, jadi sebab Photos terpental tak terekam. [dugaan] Photos terpental dan Settings membeku karena gagal menulis ke volume penuh; belum terbukti, diuji lagi sesudah ruang dibebaskan.
- [observasi] Volume #31 kotor (header: unmounted=0, jurnal berisi 17 kelompok); `unmount selesai` tak tercetak, beda dgn #22/#27. HP sudah kembali ke TWRP. Boot berikut akan memutar jurnal.
- [observasi] imagent membengkak sampai 193 MB di #29.
- Alat baru: `scripts/hfs_replay_j2.py` (putar jurnal di SALINAN). 7zz tetap melaporkan "Headers Error" sesudahnya, tetapi daftar dan isi berkas terbaca.
- Salinan p29 diambil 01:21-01:25 (hanya baca). Sempat putus: USB lepas 8 dtk (01:19:22), lalu dd TWRP 32-bit tak bisa melompat >= 2 GiB; kini lewat loop baca-saja (`hp_sync_userdata.py`).
- Rencana golden v13: tambalan QuartzCore + log persisten iOS dimatikan + ruang bebas lebih besar.
- Persiapan golden v13 (01:28-01:33, HP tak disentuh): (a) saklar log: `/defaults kern.atm_diagnostic_config = 0x8000000` di `scripts/mkadt_j2.py`; [observasi, disassembly logd] tanpa `Enable-Logging`, bit itu membuat logd mematikan log. Belum diuji di HP. (b) paket `~/hp-ready/v32smp` = kernel dl52577 + saklar itu (cpus=4, 30 Hz, batas 5 menit; pack 07e8243b..., loader cc48f577...), belum ditulis. (c) `scripts/hp/hp_write_userdata_delta.py`: tulis hanya potongan yang berbeda + verifikasi seluruh image; lolos uji dgn HP tiruan (image < 2 GiB; jalur loop >= 2 GiB belum teruji utk tulis).
- `root-v13j.img` BELUM SAH: dihentikan atas permintaan user (I/O disk laptop tinggi) sesudah penyalinan; tambalan dan sha256 belum terbukti selesai. Lanjutkan: `patch_dsc_nogpu.py IMG` (periksa) -> `--tulis` bila belum -> `sha256sum`. Tak perlu menyalin ulang bila ukuran 3885527040 B dan pemeriksaan lolos.
- Hemat I/O disk laptop: hindari menyalin/memindai image 3,9 GB berulang; satu pekerjaan berat pada satu waktu.

### PERSIAPAN UJI HP #32 (2026-12-30 pagi)
- 06:44:01 HP di Download mode (04e8:685d). TWRP (`bahan/twrp/extracted/recovery.img`, sha256 df6db460...1b0 cocok) di-flash ke partisi `boot` dgn `heimdall flash --boot ... --no-reboot` (permintaan user): "boot upload successful" 100%. Partisi recovery tak disentuh. HP lalu terbaca adb `recovery`. Loader v31smp di `boot` tertimpa: tulis ulang cache+boot sebelum reboot uji.
- [observasi] **Golden v13 SAH**: tambalan QuartzCore ternyata belum tertulis, kini ditulis (kode @0x161b3648, hash @0x5c510fdf). `root-v13j.img` 3885527040 B, sha256 `e0da61ade59b144cd879ef799beb037a876aa77b191ef4c8367ec44d9f3b082c`; bila tambalan dibalik, sha256 = golden v12 (394ac60d...), jadi salinannya utuh. Isi v13 = v12 + tambalan saja; log dimatikan lewat ADT di paket v32smp, bukan di image.
- `hp_write_userdata_delta.py`: periksa/verifikasi kini 3 kelompok paralel, hash lokal bersamaan (tetap selesai sebelum menulis). Seluruh image diperiksa 40 dtk.
- [observasi, hanya baca] p29 berbeda dari v13 pada 113 dari 927 potongan (452 MiB). BELUM ditulis, menunggu izin.
- [observasi TWRP] CPU 43,0 C, baterai 32,6 C, isi 85%.
- 06:46:57-06:51:16 (izin user) **Golden v13 ditulis ke userdata p29** dgn `hp_write_userdata_delta.py`: 113 potongan (452 MiB), verifikasi seluruh image 927/927 cocok, 258 dtk. Jalur loop >= 2 GiB untuk tulis kini terbukti.
- Paket `~/hp-ready/v32smp` ditulis ke cache+boot, baca-balik MD5 cocok. Sebelum reboot: CPU 49,1 C, baterai 33,1 C.
- **Uji HP #32 dimulai: reboot 06:51:33** (izin user). iOS v13, kernel dl52577, 4 inti, 30 Hz, batas 5 menit, log iOS dimatikan. Tujuan: scroll Settings, Photos, geser; sisa ruang volume; Home otomatis. Log -> `~/hp-logs/last_kmsg_pass32.bin`.
- [observasi] Uji #32: sampai 07:01:42 (10 menit sesudah reboot) HP belum muncul lagi di USB, padahal batasnya 5 menit (`j2_halt=300`, `j2_wdt=360`). USB lepas 06:51:33 (saat reboot) dan tak ada perangkat baru sesudahnya. Sebab belum diketahui; log belum terambil.

### HASIL UJI HP #32 (iOS v13, kernel dl52577, 4 inti): GAGAL mencapai home screen
- Log diambil 07:29:57 -> `~/hp-logs/last_kmsg_pass32.bin` (28226 B, utuh). HP masuk TWRP sendiri sekitar 07:03:50 (USB muncul 07:04:08), ±12 menit sesudah reboot, bukan 5 menit. [observasi TWRP 07:30] CPU 41,2 C, baterai 34,0 C, isi 86%.
- [observasi] Sampai akhir log (cap waktu terakhir 612,8 dtk) SpringBoard belum membuka layar; installd masih memindai aplikasi (boot pertama image baru). Settings/Photos/geser/Home otomatis TIDAK teruji.
- [observasi] Thread kernel berhenti dibangunkan timer: `j2hb` terakhir t=29557 ms; `j2halt` (t=300) tak pernah jalan; `j2cpu: inti 3 HIDUP` tak tercetak walau hanya menunggu IOSleep 5 ms.
- [kesimpulan] Pengaman suhu/waktu TIDAK andal pada 4 inti. [dugaan] HP tak direset pada ±60 dtk karena driver eMMC juga menendang WDT tiap 64 sektor; reset baru terjadi sesudah I/O sepi.
- [observasi] `Debugger synch pending`: selalu tiga inti sekaligus tak menjawab IPI dalam 10 ms, dan inti pemanggil selalu sama dalam satu uji: #30 2x dan #31 9x (inti 1,2,3 diam; pemanggil inti 0), #32 31x (inti 0,1,2 diam; pemanggil inti 3).
- **RALAT #30/#31:** "4 dari 4 inti jalan" hanya membuktikan tiap inti menyala dan menjawab IPI pertama. [dugaan kuat] sesudah itu hanya satu inti yang tetap bekerja; thread yang tersangkut di inti lain bisa menjelaskan Settings membeku di #31. Di #32 inti yang mati termasuk inti 0, tempat timer panjang (>= 1 dtk) dilayani.
- [belum diketahui] mengapa inti berhenti menjawab. Kode ack/EOI GIC terbaca benar. Langkah: pencacah IRQ/timer/IPI + keadaan tiap inti di log kernel, lalu uji singkat; pengaman suhu/waktu jangan bergantung pada satu timer; tendangan WDT driver eMMC ikut batas `j2_wdt`.
- Rencana uji #33 (pembanding): iOS v13 yang sama, kernel yang sama, **1 inti**, batas 45 menit (`j2_halt=2700 j2_wdt=2760`). Paket `~/hp-ready/v33uni` (pack 19eaecd2..., loader 35e2efaa...; pack berbeda dari v32 hanya benih acak + hash) sudah ditulis ke cache+boot, baca-balik COCOK. BELUM reboot.
- **Uji HP #33 dimulai: reboot 07:45:50** (izin user). iOS v13, kernel dl52577, 1 inti, batas 45 menit. Log -> `~/hp-logs/last_kmsg_pass33.bin`.
- 07:47-07:48 (selama uji #33) Kernel dl52577 dgn 4 inti sempat dijalankan di QEMU untuk mencari sebab inti diam; dihentikan atas permintaan user (laptop berat). **Jangan menjalankan emulator di laptop sampai user mengizinkan lagi.**
- Patch 5300 (`ci/xnu4903/patches/5300-j2-cpumon.sh`, belum diuji): dari penangan IRQ, tiap 10 dtk mencetak `j2mon` keadaan semua inti (jumlah IRQ, lama diam, PC terakhir, status WFI, cpu_signal), tak bergantung thread/timer_call. Membedakan "WFI tak terbangun" dari "tersangkut di kode".
- `j2_emmc.c`: tendangan WDT driver eMMC kini berhenti sesudah `j2_wdt` detik, jadi batas uji tetap berlaku walau thread `j2hb` mati.

### UJI HP #33 (iOS v13, 1 inti): pengamatan user, dicatat 07:56
- [observasi user] Home screen tampil. Settings terbuka, tetapi menggantung saat "General" ditekan. Jam (Clock) benar dan berjalan. Photos menutup paksa lalu layar loading hitam. Telepon terbuka, tombol navigasi di dalamnya belum berfungsi. Browser sudah menampilkan antarmuka, tetapi masih berkedip kosong. Messages bisa dipakai, keyboard tampaknya belum muncul.
- [observasi user] Geser kiri-kanan masih belum mulus. Layar memang masih 30 Hz (`j2fb: vsync 30 Hz`) dan digambar CPU, tanpa GPU.
- Settings tetap menggantung (di "General") pada 1 inti, jadi masalah 4 inti bukan satu-satunya sebab. Log kernel belum diambil.

### HASIL UJI HP #33 (iOS v13, 1 inti, 07:45:50-08:01): SEBAB APLIKASI TERTUTUP DITEMUKAN
- [observasi user, tambahan] Keyboard Messages sama sekali tak muncul; semua tombol navigasi Telepon mati.
- [observasi] Log `~/hp-logs/last_kmsg_pass33.bin`. Home otomatis BEKERJA (t=145 dan 179 dtk, layar bangun). TWRP: CPU 45,2 C, baterai 33,4 C.
- [observasi] Home + Volume Down terbaca pada t=749 dtk, tetapi unmount baru selesai sesudah t=842 dtk (±1,5-2,5 menit), jadi tampak tak bekerja. RALAT penjelasan ke user: bukan karena hitungan tombol lambat. Volume bersih.
- [observasi] **Saklar log ADT bekerja**: `/private/var/db/diagnostics` 0 MB; ruang bebas 307 MB sesudah uji.
- Alat baru `scripts/hp/hp_hfs_peek.py`: baca berkas dari volume iOS langsung di HP (hanya baca, hanya blok yang perlu; 99 laporan = 39 MB, 9 dtk). Menggantikan salinan 3,9 GB. Hasil: `~/hp-logs/after33-crash/`.
- [observasi] Photos, Settings, Telepon, Safari TIDAK crash; dimatikan watchdog iOS (0x8badf00d) karena melewati 10-20 dtk. Selama itu Photos hanya mendapat 14% CPU dan Settings 2%. RALAT: dugaan "volume penuh" bukan sebabnya (307 MB bebas, gejala tetap).
- [observasi] ±17 proses `xpcproxy` (pid 13-61) berstatus TH_RUN tetapi waktu CPU 0 dtk sesudah > 9 menit: prioritas rendah, tak pernah mendapat giliran. `identityservicesd` tak ada di daftar proses. [kesimpulan] CPU jenuh -> identityservicesd tak pernah lahir -> 80+ laporan "timed out connecting to identityservicesd" -> CPU makin jenuh.
- [observasi] SpringBoard crash 2x (t=366 dan 661 dtk iOS), tumpukan sama: SIGSEGV alamat 0, SplashBoard -> SpringBoard -> CoreVideo+0x18fe0 -> CoreFoundation. Ini yang tampak sebagai layar loading hitam. [dugaan] tekstur Metal tanpa GPU, sejenis tambalan QuartzCore.
- Langkah: (1) golden v14: nonaktifkan layanan yang tak berguna di HP ini + pastikan identityservicesd lahir atau tak ditunggu; (2) tambal jalur SplashBoard/CoreVideo; (3) 4 inti yang benar (patch 5300 untuk melacak).
- **RALAT (dicek di HP):** `identityservicesd` TIDAK ada karena kita sendiri menonaktifkannya sejak golden v11 (`/private/var/db/com.apple.xpc.launchd/disabled.plist`), bukan karena kehabisan CPU. Yang tetap berlaku: ±17 `xpcproxy` lain siap jalan tetapi 0 dtk CPU, dan laporan "timed out" memakan 268 dari ±540 dtk. Uji #27 sudah menunjukkan penonaktifan itu tak menghilangkan laporan; saat aktif (#22/#23) layanan itu hidup tetapi tak menjawab.
- [observasi] Laporan iOS di #33 bertanggal 1970: iOS belum membaca waktu asli (RTC).

### PERSIAPAN UJI HP #34: golden v14 + kernel v34uni (dicatat 08:20, HP BELUM ditulis)
- Golden **v14** `~/ipsw-j2-iphone6-1/root-v14j.img`, 3885527040 B, sha256 `eafe0589d539f609d634c8abcac4eb48c801e2659a277f2446172471f2cd5b30`. Dibuat `scripts/mkgolden_v14.py` dengan mengubah `root-v13j.img` di tempat lalu mengganti namanya (hemat disk). Blok asli di `v14-blok-asli.json`; mode `--balik` menghasilkan v13, hash sudah dicek cocok. Berkas image v13 terpisah tidak ada lagi.
- Isi v14 = v13 + tiga perubahan:
  1. IMFoundation `_IMLogGenerateStackshotWithReason` langsung kembali: menghilangkan pembuatan laporan "timed out connecting to ...".
  2. CoreFoundation `CFDictionaryApplyFunction` langsung kembali bila dict NULL. Sebab crash SpringBoard di #33: CoreVideo `CVPixelBufferCreateWithIOSurface` menerima `IOSurfaceCopyAllValues` = NULL karena kernel kita belum menyimpan atribut surface. RALAT: bukan tekstur Metal/GPU. Perbaikan yang benar nanti di kernel.
  3. `disabled.plist` berisi 24 layanan: 4 lama + assistantd, sharingd, rapportd, passd, akd, healthd, apsd, carkitd, cloudd, CallHistorySyncHelper, SafariBookmarksSyncAgent, parsecd, analyticsd, aggregated, atc, awdd, rtcreportingd, adid, OTATaskingAgent, softwareupdateservicesd. `imagent` dan `callservicesd` sengaja tetap hidup supaya Messages/Telepon/SpringBoard tidak menunggu.
- Kernel CI 52649127035 (dl52649, patch 5300 `j2mon` + batas tendangan WDT eMMC): sukses. Paket `~/hp-ready/v34uni`: 1 inti, 30 Hz, `j2_halt=2700 j2_wdt=2760`; pack `694e599e...b42b`, loader `35e2efaa...a579`; verifikasi pengemasan OK. Belum teruji di HP.
- [observasi, hanya baca] Selisih v14 dengan isi `userdata` sekarang: 48 dari 927 potongan, 192 MiB. TWRP 08:20: CPU 52,4 C, baterai 32,7 C, isi 100%.
- Alat `hp_hfs_peek.py`: bisa membaca image lokal lewat env `J2_IMG`.
- [observasi] Kernel menolak surface `80x80 fmt 420f planes 0 size 0` dari SpringBoard (0xe00002c2, 3x); `J2Display.cpp` perlu menghitung plane dari format. Belum diperbaiki.
- 08:23:58-08:26:23 v14 ditulis ke `userdata` (izin user), 192 MiB, verifikasi seluruh image COCOK. Lalu paket v34uni ditulis ke `cache`+`boot`, baca-balik COCOK. Suhu sebelum reboot: CPU 50,3 C, baterai 32,7 C, isi 100%.
- **Uji HP #34 dimulai: reboot 08:26:46** (izin user). iOS v14, kernel dl52649, 1 inti, 30 Hz, batas 45 menit. Log -> `~/hp-logs/last_kmsg_pass34.bin`.

### HASIL UJI HP #34 (iOS v14, 1 inti, 08:26:46-09:14): GAGAL, TAMBALAN v14 SALAH
- [observasi] Kembali ke TWRP 09:14:25 lewat batas waktu. Log `~/hp-logs/last_kmsg_pass34.bin`, laporan crash `~/hp-logs/after34-crash/`. TWRP: CPU 50,6 C, baterai 35,6 C. Pengamatan layar dari user belum ada.
- [observasi] Regresi: timed, locationd, geod, mobileassetd, assertiond crash berulang (SIGSEGV alamat 0 di libxpc: `xpc_get_type`/`xpc_release` menerima NULL). Di #33 tidak ada. Jumlah berkas laporan mentok di 25 per proses, jadi jumlah aslinya bisa lebih banyak.
- [sebab, dari pembongkaran kode] Tambalan `CFDictionaryApplyFunction` v14 mengubah instruksi di `0xe25c54` menjadi `ret`. Blok itu bukan hanya jalur dict bertanda: dict Objective-C biasa juga melompat ke sana (`0xe25c90`, `0xe25ca8`), sehingga isinya tak pernah dibaca. [dugaan kuat] konversi dict ke pesan XPC lalu menghasilkan NULL. Kesalahan tambalan kita, bukan kernel.
- [observasi] Laporan "timed out connecting to ..." (99 di #33) tidak ada lagi. SpringBoard tidak meninggalkan laporan crash. Karena sistemnya rusak, #34 tak bisa dipakai menilai kecepatan.
- [observasi] Dimatikan karena batas memori per proses: wifid 16x, imagent 8x, mediaserverd 1x (dari 25 JetsamEvent). Belum ditangani.
- [observasi] `j2mon` bekerja sampai t=2760 dtk (kernel dl52649, 1 inti). `j2halt` mulai t=2700, sync selesai, tetapi unmount tak selesai sebelum WDT: volume TIDAK bersih. Jeda 60 dtk antara `j2_halt` dan `j2_wdt` kurang.
- **Golden v15** `~/ipsw-j2-iphone6-1/root-v15j.img`, 3885527040 B, sha256 `48fdf5a5217827f41dee7c24dad85850716c478dc557c9223cbb9c8ab10c9e55`, `scripts/mkgolden_v15.py` (menggantikan mkgolden_v14.py): sama dengan v14, tetapi cek NULL disisipkan di `0xe25c60` tanpa menimpa blok Objective-C (`cbz x0` ke `ret` di `0xe25c44`; tempatnya dari menggabungkan `add`+`ldr`). Pembongkaran ulang dan "balik = v13" sudah dicek cocok. Belum teruji di HP. Image v14 tidak ada lagi.
- [observasi, hanya baca] Selisih v15 dengan `userdata`: 45 potongan, 180 MiB. `cache`+`boot` masih sama persis dengan v34uni, tak perlu ditulis ulang.
- 09:20:12-09:23:14 v15 ditulis ke `userdata` (izin user), 180 MiB, verifikasi seluruh image COCOK. `cache`+`boot` tidak ditulis (tetap v34uni). Suhu sesudah menulis: CPU 59,2 C, baterai 34,7 C, isi 100%.
- **Uji HP #35 dimulai: reboot 09:23:24** (izin user). iOS v15, kernel dl52649, 1 inti, 30 Hz, batas 45 menit. Log -> `~/hp-logs/last_kmsg_pass35.bin`.
- [observasi user, dilaporkan 09:41, uji #35 masih berjalan] Home screen tampil di v15. Settings terbuka, tetapi General masih belum bisa dibuka. Aplikasi lain belum dilaporkan.
- [observasi user, dilaporkan 09:42, uji #35 masih berjalan] RALAT baris sebelumnya: Settings > General AKHIRNYA TERBUKA, hanya lama. Pertama kali General terbuka di 1 inti (di #33 menggantung). Lama tunggu tidak diukur.
- [observasi user, dilaporkan 09:52, uji #35] Photos terbuka normal (di #33 tertutup paksa). Tombol navigasi Telepon bisa dipencet (di #33 mati). Keyboard Messages masih tidak muncul. Safari menutup paksa ke home screen. Geser kiri-kanan masih kurang mulus. User menilai uji sudah cukup.

### HASIL UJI HP #35 (iOS v15, 1 inti, 09:23:24-09:59): KEMAJUAN; BIANG CPU JENUH DITEMUKAN
- [observasi] Diakhiri user lewat Home + Volume Down; unmount selesai, volume bersih, bebas 278 MB. TWRP: CPU 45-48 C, baterai 34 C, isi 100%. Log `~/hp-logs/last_kmsg_pass35.bin`, laporan `~/hp-logs/after35-crash/`, preferensi `~/hp-logs/after35-cfg/`.
- [observasi] SpringBoard tidak crash; kerusakan v14 (timed, locationd, dst.) tak muncul lagi. ndoagent SIGABRT 25x, Preferences SIGTRAP 1x (ControlCenterServices). Dimatikan karena batas memori: callservicesd 11x, imagent 3x, mediaserverd 1x, wifid 1x.
- [observasi] Safari dan MobileSlideShow (2x) dimatikan watchdog 20 dtk (0x8badf00d); Safari hanya memakai ±0,5 dtk CPU selama itu.
- [observasi, dari 122 tumpukan thread] 11 layanan (SpringBoard, timed, locationd, nsurlsessiond, accountsd, tccd, imagent, mediaserverd, coreduetd, callservicesd, wifid) dan Settings terus menyambung ulang ke identityservicesd, yang kita matikan sejak v11: `-[IDSDaemonController _connectToDaemonWithLaunch:...]`, tunggu sampai 120 dtk, masing-masing ±7% CPU. [kesimpulan] ini biang CPU jenuh; [dugaan] juga sebab Safari tertutup.
- [observasi] Pada 1 inti CPU tak pernah tidur (j2mon `tidur=0`): SIGPdisabled hanya dihapus oleh IPI pertama, yang tak pernah ada di 1 inti. Ikut membuat HP panas.
- [dugaan, belum diuji] Di 4 inti jalur WFI justru aktif; itu bisa jadi sebab tiga inti diam di #30-#32. Boot-arg bawaan xnu `wfi=0` bisa mengujinya tanpa mengubah kernel.
- [belum diketahui] Sebab keyboard Messages tak muncul.

### PERSIAPAN UJI HP #36: iOS v16 + kernel patch 5400 (dicatat 10:10, HP BELUM ditulis)
- **iOS v16** dibuat dengan menambal volume v15 di tempat: `scripts/hp/hp_patch_v16.py`, 27 blok 4 KiB (108 KiB), cadangan blok asli + baca-balik, menolak volume kotor / jurnal berisi. Mode periksa di HP lolos. Golden lokal: `root-v16j.img` (dari v15, 21 blok; balik lewat `v16-blok-asli.json`; sha256 belum dihitung demi disk). Berkas image v15 terpisah tidak ada lagi.
  1. IDS.framework: dua lompatan (cache+0xC5EC0D4, +0xC5F01C4) dipaksa ke jalur resmi "isNonUIInstall", jadi tak menunggu identityservicesd.
  2. `_GSEventIsHardwareKeyboardAttached` selalu 0 dan `AppleKeyboards` diisi. Percobaan; sebab keyboard belum terbukti.
  3. Nama perangkat "J2 Prime by svegalabs"; nama jaringan "J2-Prime".
  4. Reduce Motion + Reduce Transparency; ndoagent dimatikan; batas memori wifid 40, callservicesd 60, imagent 80, mediaserverd (tak aktif) 90 MB.
- **Kernel** CI 52668410544 (patch 5400): suhu CPU dibaca tiap 5 dtk, uji diakhiri bersih bila >= 85 C tiga kali berturut (`j2_tmax`); baterai asli s2mu005 (hanya dibaca), uji diakhiri bila <= 3% dan tidak diisi; 1 inti boleh tidur (`wfi=0` mematikan); surface 420f/420v tanpa PlaneInfo diterima; jumlah swap dan lama salin dicatat; `build.sh` berhenti bila patch gagal. Belum teruji di HP.
- Rumus suhu cocok dgn sumber vendor (raw 3300 = 51,9 C); rumus persen/tegangan/arus baterai sama dgn driver s2mu005 vendor.
- Kernel CI 52668410544 (`dl52668`) sukses, tak ada patch gagal. Paket `~/hp-ready/v36uni`: 1 inti, 30 Hz, `j2_halt=2700 j2_wdt=3000` (jeda unmount kini 300 dtk); pack `b781fc44...30cb`, loader `e98a17da...5684`; verifikasi pengemasan OK.
- 10:37 v36uni ditulis ke `cache`+`boot`, baca-balik COCOK. `userdata` BELUM ditulis: periksa ulang v16 tetap 27 blok, sha256 gabungan `a80f0a78c55d04118d337662a31fc8515e9e819b26eac31843f284927373514e`. Suhu: CPU 41,2 C, baterai 33,1 C, isi 100%. Menunggu izin user untuk menulis dan reboot.
- [risiko] WFI pertama kali aktif di 1 inti. Bila HP diam/membeku saat boot, buat paket yang sama dengan `wfi=0`.
- v16 ditulis ke `userdata` (izin user): 27 blok, baca-balik COCOK, 6 plist terbaca utuh dari HP. Blok asli: `~/hp-logs/v16-blok-asli-hp.json`.
- **Uji HP #36 dimulai: reboot 11:10:01** (izin user). iOS v16, kernel dl52668, 1 inti, 30 Hz, batas 45 menit. Log -> `~/hp-logs/last_kmsg_pass36.bin`.
- [observasi user, dilaporkan 11:23, uji #36] Home screen tampil. About: Name = "J2 Prime by svegalabs", 12.5.8, iPhone 5s, kapasitas 4 GB, tersedia 236,3 MB; model number, serial, Wi-Fi, Bluetooth N/A. About masih lama dimuat. Settings terbuka agak cepat. Ganti bahasa berfungsi. Baterai penuh + mengisi (sesuai keadaan). HP terasa lebih adem (kesan). **Safari tidak lagi tertutup sendiri**, tetapi lambat terbuka. Keyboard Messages masih TIDAK muncul (dua percobaan v16 tak menolong). Layar masih kurang mulus. User menilai banyak kemajuan; uji diakhiri lewat Home + Volume Down.

### HASIL UJI HP #36 (iOS v16, 1 inti, 11:10:01-11:24:20): TERBAIK SEJAUH INI
- [observasi] Diakhiri user (Home + Volume Down), unmount selesai, volume bersih, bebas 265 MB. Log `~/hp-logs/last_kmsg_pass36.bin`, laporan `~/hp-logs/after36-crash/`.
- [observasi] Laporan baru hanya 2 (di #35 puluhan): mediaserverd SIGABRT 1x (saat boot, AVConference), Preferences watchdog 10 dtk 1x (Settings hanya dapat 0,002 dtk CPU; SpringBoard terbanyak, 58 dtk sejak boot). Nol pembunuhan batas memori.
- [observasi] Driver baru bekerja: suhu CPU puncak 51,5 C; baterai 4350 mV, 96,5-99,6%, mengisi 35-111 mA. SIGPdisabled hilang (`sig=0x0`). j2mon `tidur=0` tak bisa dipakai menilai tidur (inti yang mencetak selalu sedang bangun).
- [observasi] Layar: saat dipakai 334 swap dalam 30 dtk (±11 gambar/dtk), lama salin hanya 1,4 ms per swap. [kesimpulan] yang membatasi bukan salinan atau vsync 30 Hz, melainkan waktu menggambar di CPU; menaikkan ke 60 Hz saja tak akan membuat geser mulus.
- [observasi] Surface 420f 80x80 SpringBoard masih ditolak: PlaneInfo ada dan bpe default 4. Diperbaiki di J2Display.cpp (belum teruji).
- [observasi] Keyboard: `app_usage_database.plist` mencatat keyboard Messages tampil 24 dan 147 dtk, tetapi `Caches/com.apple.keyboards` hanya berisi berkas versi, tanpa gambar tombol (cache UIStatusBar terisi). Pada iOS 12 keyboard ditampilkan lewat pengatur di SpringBoard (`com.apple.UIKit.KeyboardManagement.hosted`). [dugaan] jendela keyboard tak pernah dipasang lewat jalur itu.

### PERSIAPAN UJI HP #37: iOS v17 + 4 inti dengan wfi=0 (dicatat 11:32)
- **iOS v17** = v16 + satu instruksi UIKitCore (`+[_UIRemoteKeyboards enabled]` = NO, cache+0x2D584064): keyboard digambar aplikasi sendiri. Alat: `scripts/hp/hp_patch_ios.py` (dulu hp_patch_v16.py; `J2_V=17` default). 2 blok, 8 KiB, sha256 gabungan `d6903fa22d857225822194ee69e6671c4ec4f9601921a7549335817132ace90a`. BELUM ditulis ke HP maupun golden lokal.
- Paket `~/hp-ready/v37smp` (kernel dl52668): `cpus=4 wfi=0 j2_halt=900 j2_wdt=1080 j2_tmax=75`; pack `cc246246...27cf`, loader `2e4a8eed...2333`; ditulis ke `cache`+`boot`, baca-balik COCOK. Tujuan: menguji dugaan bahwa WFI membuat tiga inti diam (#30-#32).
- Risiko: bila inti tetap diam, uji macet sampai WDT dan volume kotor (jurnal diputar saat boot berikut). Kembali ke paket stabil: `~/hp-ready/v36uni`.
- v17 ditulis ke `userdata` (izin user): 2 blok, baca-balik COCOK. Blok asli: `~/hp-logs/v17-blok-asli-hp.json`.
- **Uji HP #37 dimulai: reboot 11:34:12** (izin user). iOS v17, kernel dl52668, 4 inti, `wfi=0`, batas 15 menit. Log -> `~/hp-logs/last_kmsg_pass37.bin`. CI kernel berikutnya: 52679776862.
- [observasi user, uji #37] 11:34:56 logo Samsung; 11:36:08 logo Apple; 11:37:42 home screen (±3,5 menit sejak reboot). Buka aplikasi terasa lebih cepat; geser masih kurang mulus. Keyboard Messages tetap TIDAK muncul dan tampilan tak bergeser sama sekali. HP lebih panas daripada 1 inti. Layar **menekan sendiri** (sentuhan hantu). **11:41:22 layar macet**, tak merespons lagi (±7 menit sejak reboot). User menunggu HP kembali ke TWRP.

### HASIL UJI HP #37 (iOS v17, 4 inti, `wfi=0`, 11:34:12-11:43:05)
- [observasi] Diakhiri Home + Volume Down pada t=444 dtk, sync dan unmount selesai, volume bersih, bebas 233 MB. Log `~/hp-logs/last_kmsg_pass37.bin`, laporan `~/hp-logs/after37-crash/`.
- [observasi] Keempat inti melayani interupsi sampai akhir, tak ada "synch pending" (gejala #30-#32). [kesimpulan sementara, satu uji] WFI memang yang membuat inti diam; `wfi=0` menghindarinya.
- [belum terbukti] Layar "macet" 11:41:22: swap masih jalan sampai dekat t=444, jadi bisa sebagian karena proses akhiri uji.
- [observasi] Suhu CPU puncak 73,8 C (batas 75). Baterai berkurang walau mengisi (-75...-147 mA).
- [observasi] Satu thread mediaserverd memakai 187,8 dtk CPU (±1 inti penuh), launchd 159 dtk: `BTAudioHALPlugin.driver` terus menyambung ulang ke bluetoothd yang tak ada. Terjadi juga di #36.
- [observasi] Safari SIGABRT 3x: `-[AppleSpell dataBundlesForLanguage:]` -> `arrayWithObject:nil`, sebab folder `ProofReader.framework` tak ada di image.
- [observasi] Sentuhan hantu: log jari tertimpa di ring (dibanjiri `sel 72`), sebab belum diketahui.
- **[akar, terbukti dari kode] Keyboard**: `-[TUIKBGraphSerialization keyboardPrefixForWidth:andEdge:]` memilih tata letak terlebar yang <= lebar layar. Tabel di `KBLayouts_iPhone.dat`: tegak 320/375/414/768/1024, mendatar 480/568/667/736/1024/1366. Layar kita 270 poin -> nil -> tanpa bentuk. Dugaan v16 (keyboard fisik) dan v17 (keyboard jarak jauh) keliru; tambalan v17 dibiarkan.

### PERSIAPAN UJI HP #38: iOS v18 + kernel baru (HP BELUM ditulis)
- **iOS v18** (`hp_patch_ios.py`, `J2_V=18`, kini default), 8 blok:
  1. Keyboard: bila tak ada yang cocok, pakai tata letak tersempit (cache+0x27B2B3BC); x + lebar kotak tombol dikali 270/320 di `CGRectForOffset:` (cache+0x27B2ABEC; tombol 32 -> 27 poin). Keyboard mendatar ikut mengecil padahal 480 pas; belum diurus.
  2. ProofReader `arrayWithObject:` -> `array` (cache+0x916EFFC, +0x916F000).
  3. `BTAudioHALPlugin.driver/Info.plist`: CFPlugInTypes/Factories dikosongkan supaya tak dimuat.
- v17 + v18 sudah diterapkan ke golden lokal `root-v16j.img` (cadangan `v17-blok-asli.json`, `v18-blok-asli.json` di folder yang sama); hasil dibongkar ulang, instruksi benar. Perilaku belum teruji.
- **Kernel**: jari baru harus terbaca 2x berturut dalam jarak 80 piksel, koordinat di luar layar ditolak, 64 kejadian jari terakhir + jumlah yang ditolak dicetak saat uji diakhiri lewat tombol; `sel 72` hanya dicatat 8x. CI 52679776862 dibatalkan (tercakup di build baru).
- v18 ditulis ke `userdata` (izin user): 8 blok, sha256 gabungan `8cd6b43aab0c8c50e99ef7be98cb97d27a7c8d783378f959a80c89973ab60fcc`, baca-balik COCOK. Blok asli: `~/hp-logs/v18-blok-asli-hp.json`. Kernel baru: CI 52682143485 (masih dibangun). Izin reboot uji #38 (4 inti) sudah diberikan.
- Kernel CI 52682143485 (`dl52682`) sukses. Paket `~/hp-ready/v38smp` (`cpus=4 wfi=0 j2_halt=900 j2_wdt=1080 j2_tmax=75`; pack `04ee4700...aa0e`, loader `2e4a8eed...2333`) ditulis ke `cache`+`boot`, baca-balik COCOK.
- **Uji HP #38 dimulai: reboot ±12:19:12** (izin user). iOS v18, 4 inti, batas 15 menit. Log -> `~/hp-logs/last_kmsg_pass38.bin`.

### HASIL UJI HP #38 (iOS v18, 4 inti, `wfi=0`, 12:19:12-12:30:06)
- [observasi user] Logo Samsung 12:19:24, logo Apple 12:21:35, home screen 12:27:10. **KEYBOARD MESSAGES MUNCUL**, tampilan naik, tombol P/hapus utuh. Saat menekan caps lock layar membeku, Home tak merespons, lalu kembali ke TWRP.
- [observasi] Bukan caps lock: `SUHU 75,0 C >= 75 C -> akhiri uji` tercatat tepat SEBELUM ketukan caps lock (37,813); tugas dibekukan, unmount selesai t<600, volume bersih. Pengaman suhu bekerja untuk pertama kali.
- [observasi] Suhu 58 C pada t=30 dtk (belum ada aplikasi), 73 C saat home screen. [kesimpulan] `wfi=0` = empat inti berputar tanpa henti.
- [observasi] t=198 dtk: memori hampir habis, belasan proses dibunuh jetsam; home screen baru tampil ±t=460. Sebab dicari.
- Log `~/hp-logs/last_kmsg_pass38.bin`.

### Kernel berikutnya (patch 5500)
- `wfi=3`: istirahat lewat WFE + event stream 79 us, cache tetap koheren, interupsi tertunda dibaca dari ISR_EL1. Alasan: `wfi=1` mengosongkan L1 lalu WFI (tersangka inti diam #30-#32), `wfi=0` terlalu panas. Belum teruji.
- Persen istirahat per inti dicetak tiap 30 dtk; daftar sentuhan dicetak pada semua jenis akhir uji; log "membuka user client" dibatasi 40.
- [akar, #38] Memori habis: mediaserverd 1,1 GB, 4x (JetsamEvent pada t=180-380 dtk; #36 dan #37 nol pembunuhan). Satu-satunya perubahan yang menyangkut suara = plist BTAudioHALPlugin yang dikosongkan di v18. Cara itu keliru, dibatalkan.
- **iOS v19** (`J2_V=19`, kini default): plist plugin dikembalikan (isi sama, 1145 B); biner plugin +0x25148 `cbz` -> `b`: penangan galat XPC selalu menunggu 1 dtk (`dispatch_after` bawaan) sebelum menyambung ulang ke bluetoothd; hash halaman sha256 di CodeDirectory diperbarui. Diterapkan ke golden lokal (cadangan `v19-blok-asli.json`). HP baru DIPERIKSA: 4 blok, 16 KiB, sha256 gabungan `e920cc5fa91f8e00b70b20b2245eb0a42a017782fcecfe1e3ac5da5899a0d92c`.
- Kernel CI 52687472720 (patch 5500) sedang dibangun. Rencana uji #39: 4 inti, `wfi=3`, `j2_tmax=80`, batas 15 menit.
- v19 ditulis ke `userdata` (izin user): 4 blok, sha256 gabungan `e920cc5fa91f8e00b70b20b2245eb0a42a017782fcecfe1e3ac5da5899a0d92c`, baca-balik COCOK. Blok asli: `~/hp-logs/v19-blok-asli-hp.json`. Izin reboot uji #39 (4 inti) sudah diberikan; menunggu kernel CI 52687472720.
- Kernel CI 52687472720 (`dl52687`) sukses. Paket `~/hp-ready/v39smp` (`cpus=4 wfi=3 j2_halt=900 j2_wdt=1080 j2_tmax=80`; pack `3665c324...7af6`, loader `54e4e4cc...9817`) ditulis ke `cache`+`boot`, baca-balik COCOK.
- **Uji HP #39 dimulai: reboot 13:00:19** (izin user). iOS v19, 4 inti, batas 15 menit. Log -> `~/hp-logs/last_kmsg_pass39.bin`.

### HASIL UJI HP #39 (iOS v19, 4 inti, `wfi=3`, 13:00:19-13:19:20): home screen TIDAK muncul
- [observasi user] Tertahan di logo Apple. [observasi] Kernel hidup sampai batas 900 dtk, unmount bersih. Log `~/hp-logs/last_kmsg_pass39.bin`, laporan `~/hp-logs/after39-crash/`.
- **[observasi] Istirahat WFE (patch 5500) BEKERJA**: inti menganggur 54-96%, suhu 45-58 C (`wfi=0` di #38: 58-75 C), baterai mengisi, tak ada inti yang diam sebelum tugas dibekukan.
- [observasi] mediaserverd crash 27x + 1,14 GB sampai jetsam. Dua jenis: (1) SIGSEGV di BTAudioHALPlugin+0x24ee0 (`xpc_connection_send_message` dgn sambungan nil, lewat jalur tunda) = akibat tambalan v19; (2) SIGABRT, exception C++ di antrean dispatch, sama seperti #23.
- [observasi] Pemakan memori: `VirtualAudio.plugin` (+0x175e84 -> +0x186fc4, malloc) di dalam `AudioObjectGetPropertyData` <- CoreMedia; thread utama menunggu di `AVConferenceServerStart` -> `AudioComponentInstanceNew`.
- [kesimpulan] Kebocoran 662 MB di #23 = masalah yang sama. [dugaan] Putaran sambung-ulang plugin Bluetooth menahan mediaserverd sebelum sampai ke sana; begitu dihentikan (v18, v19) kebocoran muncul. Plist v18 bukan sebab langsungnya (ralat catatan #38).
- **iOS v20** (`J2_V=20`, kini default): biner plugin Bluetooth kembali asli (halaman dicocokkan dgn blok asli HP). Golden lokal sudah; HP baru DIPERIKSA: 2 blok, 8 KiB, sha256 gabungan `f33d0f777fe1b91753ea46c1def842c3e891fe6d6c64c5b3f7c6152154d8cea7`.
- Paket `~/hp-ready/v40smp` (kernel dl52687, `cpus=4 wfi=3 j2_halt=1800 j2_wdt=2100 j2_tmax=80`; pack `f379a852...561a`, loader `621a62a2...0a4d`): OK: baca-balik cache dan boot COCOK
- Berikut: driver audio atau perangkat suara tiruan supaya VirtualAudio tak bocor, lalu putaran plugin Bluetooth bisa dimatikan.
- v20 ditulis ke `userdata` (izin user): 2 blok, sha256 gabungan `f33d0f777fe1b91753ea46c1def842c3e891fe6d6c64c5b3f7c6152154d8cea7`, baca-balik COCOK. Blok sebelumnya: `~/hp-logs/v20-blok-asli-hp.json`.
- **Uji HP #40 dimulai: reboot 13:23:10** (izin user). iOS v20, kernel dl52687, 4 inti, `wfi=3`, batas 30 menit. Log -> `~/hp-logs/last_kmsg_pass40.bin`.

### HASIL UJI HP #40 (iOS v20, 4 inti, `wfi=3`, reboot 13:23:10, di TWRP lagi 13:34:25): BERHASIL
- [observasi user] Keyboard Messages dan Safari aman; hangat saja; membuka aplikasi lumayan cepat. Geser layar masih patah-patah. Sentuhan hantu pada 13:30:59.
- [observasi] Tak ada laporan crash baru, tak terlihat jetsam; suhu puncak 67,0 C (dipakai: 60-64 C); baterai 99%; diakhiri tombol pada t=562 dtk, unmount bersih. Log `~/hp-logs/last_kmsg_pass40.bin`.
- [observasi] Saat sibuk: 332 gambar per 30 dtk (rata-rata +-11/dtk), menyalin piksel hanya 1,6 ms per gambar, inti menganggur 34/36/69/78%. [dugaan] Pembatasnya penggambaran di CPU (tanpa GPU), sebagian besar satu thread; bukan 30 Hz layar. Kecepatan CPU di iOS belum pernah diukur.
- [observasi] Sentuh: 992 kejadian, 108 ditolak karena hanya sekali baca; puluhan sentuhan di titik yang sama dalam satu menit: (53,49x), (481,493), (270,85-118).
- [observasi] Beda driver kita dengan driver Android (bt541_ts.c): byte ke-3 di 0x0080 = JUMLAH jari (kita kira bitmask); Android hanya membaca saat INT (GPIO62) rendah dan menolak status 0/1/0xffff/bit 13; titik jari ke-i ada di register 0x0082 + 4*i. [dugaan] Cara baca kita = sebab sentuhan hantu; belum terbukti.

### Kernel berikutnya (belum teruji)
- `J2Input.cpp`: `zt_poll` ditulis ulang mengikuti driver Android, tiap 8 ms, 5 jari lewat FIFO 8 byte (tanpa DMA); jari baru harus bertahan 3 bacaan; bingkai telapak ditolak; daftar sentuhan mencatat status, jumlah, lebar, INT. Boot-arg `j2_tsp_opt` = register 0x0116 (bit 0 = mode charger, bawaan 0).
- `J2Sensors.cpp`: tiap 30 dtk mencetak kecepatan CPU terukur (rantai 64.000 penjumlahan) dan register ARMPLL.
