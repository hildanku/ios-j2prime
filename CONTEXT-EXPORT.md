# CONTEXT-EXPORT - serah-terima (2026-12-29, sesudah uji HP #21)

Bahasa kerja dengan user: Indonesia. Label: [observasi] = terukur, [dugaan] = belum terbukti.
Repo ini PUBLIK: jangan menulis keterangan pribadi user, serial/IMEI/MAC asli, atau artefak Apple di berkas maupun commit.

## Tujuan
iOS 12.5.8 (userland iPhone6,1, build 16H88) di Samsung SM-G532G (J2 Prime, MT6737T) dengan kernel xnu-4903 buatan sendiri, sampai bisa dipakai (home screen, sentuh, tombol).

## Keadaan sekarang
- [observasi] **Sentuh (1 jari), tombol Home/Volume, RAM 1,3 GB, 30 Hz, dan anti-tidur terbukti di HP** (uji #23/#24). Sampai uji #24 layar masih Setup "Hello".
- HP: `userdata` = golden **v11** (ForceNoBuddy + identityservicesd nonaktif); `cache` + `boot` = **v26** (kernel dl52503 = CI 52503751277, SMP `cpus=4`, 60 Hz).
- Uji #25 dimulai 18:53:46 (2026-12-29). Log -> `~/hp-logs/last_kmsg_pass25.bin`.
- Kernel v27 (CI 52509756128): tahan Home + Volume Down ~4 dtk = akhiri uji; belum dikemas.

## Langkah berikut (urut)
1. Baca log uji #25: `j2cpu:` (inti hidup?), panic, `killing_`, tombol/sentuh.
2. Bila gagal boot karena SMP: `cpus=1` di `phase4/m3/bootargs.h` (kernel sama), kemas ulang.
3. Bila masih "Hello": cek status aktivasi (`mobileactivationd.log`: `should_hactivate`, `Activation State`); boot-arg `enable-hactivation-ma=1` sudah dipasang.
4. mediaserverd: 662 MB + SIGABRT (NSException di NSOperationQueue); cari isi exception.
5. Baca DMA sentuh (5 jari) masih gagal; baterai palsu terdaftar tetapi UI masih merah (powerd?).
6. Cmdline 254/255 byte: argumen baru harus menggantikan yang lama.

## Akar masalah yang sudah selesai (jangan diulang)
| Gejala | Sebab | Perbaikan |
|---|---|---|
| launchd tak menghidupkan ulang layanan; timer userland molor | `*-frequency` di ADT u32, kernel membaca 8 byte -> `mach_timebase_info` ngawur | u64 di `scripts/mkadt_j2.py` |
| mediaserverd SIGTRAP di `AudioSessionInfo::AddPropertyListener` | `/Library/Audio` (VirtualAudio.plugin) terbuang sejak golden v3 | `scripts/mkgolden_v8.sh` |
| lockdownd/wifid/mediaserverd menunggu selamanya | libMobileGestalt menunggu `IONetworkController` untuk MAC Wi-Fi | MAC sintetis di `/chosen` ADT |
| lockdownd menunggu fairplayd | fairplayd.H2 keluar tanpa perangkat keras, port tetap terdaftar | dinonaktifkan di `disabled.plist` |
| SpringBoard menunggu migrasi data | datamigrator lama/tak selesai | `LastSystemVersion` + `LastMigrationSystemVersion` di golden v5 |
| Memori habis oleh surface layar | IOMFB sel 0x31 dijawab 0 | `J2Display.cpp` menjawab 1 |

## Golden root (image `userdata`), di `~/ipsw-j2-iphone6-1/`
- v8 `root-v8j.img`, 7588920 sektor, sha256 `5658fddcb45ee32d22003ac4b2773a15d1ae2ac795482d62a4dc5b228bda6d78`. Dibuat `scripts/mkgolden_v8.sh` (stage10). Nonaktif: fairplayd.H2, CommCenter, bluetoothd.
- Cadangan: v7 (tanpa /Library/Audio), v5. Ukuran image HARUS = `j2_emmc_len` 7588920.
- Sengaja tak ada dibanding IPSW: Setup.app, SharingViewService, AppStore, Health, FindMyiPhone, Diagnostics, PreferenceBundles, AccessibilityBundles, sebagian besar LinguisticData, beberapa framework besar, Ringtones, PingFang. Curigai daftar ini dulu bila ada fitur yang mati.

## Alur kerja
- Repo git sendiri, bersarang di repo induk (proyek HP lain, milik pihak lain: jangan di-push). Remote kerja: `j2` = hildanku/ios-j2prime, branch `main`. `origin` = repo lama, tak dipakai.
- CI kernel: `gh workflow run xnu4903.yml -R hildanku/ios-j2prime --ref main -f machine_config=MT6737T -f kernel_config=RELEASE`. Patch: `ci/xnu4903/patches/`, sumber: `ci/xnu4903/files/`. Cek `Traceback` di log walau CI hijau.
- Unduh: `scripts/hp/dl_artifact.sh RUN kernel-MT6737T kernel-src/built/dlNNNNN/out.zip` (jalankan di latar belakang, bisa beberapa menit).
- Pack: ubah `CMDLINE` di `phase4/m3/bootargs.h` (maks 255 byte) -> `scripts/build_m3h.sh KERNEL` -> salin `phase4/m3/out/{pack_h.bin,boot_m3h_main.img}` ke `~/hp-ready/vNN`.
- HP (di TWRP): `scripts/hp/hp_flash_bootcache.sh PACK LOADER`; `J2_CONFIRM_USERDATA=ya scripts/hp/hp_write_userdata.sh IMG SHA256` (±27 menit); `adb reboot`; `scripts/hp/hp_wait_twrp.sh OUT MENIT`.
- Log HP hanya 64 KB pertama lalu berhenti: kurangi diagnostik untuk uji panjang.
- TWRP hilang: Download Mode (Vol Down+Home+Power) -> `heimdall flash --boot bahan/twrp/extracted/recovery.img --no-reboot`.
- QEMU: `scripts/qemu-j2.py KERNEL --fast --vblk IMG --extra=-s ...`; layar: `scripts/qemu_view.py`. Jam guest ±4,8x jam nyata. Boot pertama sebuah image lambat karena installd memindai aplikasi; [dugaan] boot kedua di HP jauh lebih cepat karena hasilnya tersimpan. QEMU memakai snapshot, jadi selalu seperti boot pertama.
- Simbol: `scripts/j2td_sym.py LOG PID...`; slide dyld cache berbeda tiap boot, jadi jangan memakai slide dari log lain.
- gdb: lihat `scripts/gdb/README.md`.

## Aturan izin
- Tanpa tanya: tulis `boot` p14 + `cache` p27 lewat TWRP (dengan verifikasi), push `j2`, jalankan CI.
- Tanya sebelum TIAP `adb reboot`.
- `userdata` p29: konfirmasi eksplisit tiap penulisan (partisi, ukuran, sha256).
- Jangan sentuh bootloader, recovery, modem, persist, backup.
- Jangan menumpuk loop tunggu di latar belakang. Matikan QEMU bila sudah tak dipakai.
