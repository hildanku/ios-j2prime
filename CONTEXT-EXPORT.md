# CONTEXT-EXPORT - serah-terima (2026-12-29, sesudah uji HP #21)

Bahasa kerja dengan user: Indonesia. Label: [observasi] = terukur, [dugaan] = belum terbukti.
Repo ini PUBLIK: jangan menulis keterangan pribadi user, serial/IMEI/MAC asli, atau artefak Apple di berkas maupun commit.

## Tujuan
iOS 12.5.8 (userland iPhone6,1, build 16H88) di Samsung SM-G532G (J2 Prime, MT6737T) dengan kernel xnu-4903 buatan sendiri, sampai bisa dipakai (home screen, sentuh, tombol).

## Keadaan sekarang
- **[observasi] Uji HP #21: layar "Hello" Setup iOS tampil < 5 menit setelah reboot** (status bar "No Service", ikon baterai merah kosong, "Press home to open", tombol info). Ini BUKAN home screen berisi ikon.
- HP: `userdata` p29 = golden **v8**; `cache` p27 + `boot` p14 = **v22** (kernel dl52456 = CI 52456302174).
- Uji #21 memakai `j2_halt=2700 j2_wdt=2760`: HP kembali sendiri ke TWRP ±46 menit setelah reboot. Log -> `~/hp-logs/last_kmsg_pass21.bin`.

## Langkah berikut (urut)
1. (SELESAI) Log uji #21: tanpa panic/crash s/d t=1564 dtk (batas log), 17 proses idle di-jetsam, volume bersih. HP kini di TWRP.
2. **Lewati Setup** agar sampai home screen berisi ikon. [observasi] `Applications/Setup.app` (23 MB) tidak ada di image kita, jadi "Press home to open" tak punya aplikasi untuk dibuka. Pilihan: tandai Setup selesai lewat preferensi `com.apple.purplebuddy` [dugaan: cukup], atau kembalikan Setup.app. Uji di QEMU dulu, lalu golden v9 (tulis `userdata` butuh izin eksplisit).
3. **Tombol Home/Power/Volume** (`mtk-kpd` + `gpio_keys`), lalu **sentuh** (Zinitix BT541 di I2C3): lihat `TOUCH-DESIGN.md`. Keduanya butuh lapis HID iOS 12 di kernel.
4. Memori: sisa ±45-50 MB saat uji #20; ±30 proses idle di-jetsam. Cari penghematan (nonaktifkan layanan tak berguna).
5. Baterai palsu (IOPMPowerSource) agar iOS tak menganggap baterai kosong.
6. Ditunda atas permintaan user: multi-core. Prioritas rendah: CommCenter/modem, fairplayd.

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
