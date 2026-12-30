# CONTEXT-EXPORT - serah-terima (2026-12-30, sesudah uji HP #31)

Bahasa kerja dengan user: Indonesia. Label: [observasi] = terukur, [dugaan] = belum terbukti.
Repo ini PUBLIK: jangan menulis keterangan pribadi user, serial/IMEI/MAC asli, atau artefak Apple di berkas maupun commit.

## Tujuan
iOS 12.5.8 (userland iPhone6,1, build 16H88) di Samsung SM-G532G (J2 Prime, MT6737T) dengan kernel xnu-4903 buatan sendiri, sampai bisa dipakai (home screen, sentuh, tombol).

## Keadaan sekarang (2026-12-30 01:20)
- [observasi] **Home screen iOS tampil dan bisa dipakai; Settings dan Messages terbuka; 4 inti CPU jalan** (uji #30/#31). Sentuh 1 jari, Home/Volume (terbaca), RAM 1,3 GB, layar 30 Hz.
- **TERBARU (30 Des, siang):** **uji #40 BERHASIL** (iOS v20, 4 inti, `wfi=3`, `cache`+`boot` = v40smp): keyboard aman, puncak 67 C, tanpa crash baru, unmount bersih. HP di TWRP. Sisa: geser patah-patah (+-11 gambar/dtk) dan sentuhan hantu. Kernel uji #41 (baca sentuh seperti driver Android, 5 jari, ukur kecepatan CPU) sedang disiapkan; `userdata` tak perlu ditulis. Paket stabil 1 inti: `~/hp-ready/v36uni`. Kernel uji #41 = CI 52696285736 (commit e543bf3); sesudah sukses: unduh, kemas v41smp (`cpus=4 wfi=3 j2_halt=1800 j2_wdt=2100 j2_tmax=80`), tulis `cache`+`boot`, minta izin reboot. Belum ada yang ditulis ke HP.
- Yang diperiksa di #41: sentuhan hantu, dua jari (cubit), baris `CPU .. MHz` di log. JANGAN menghentikan putaran BTAudioHALPlugin sebelum VirtualAudio dibereskan.
- Jangan menjalankan emulator di laptop sampai user mengizinkan lagi.
- **4 inti:** pakai `wfi=3` (patch 5500, terbukti di #39/#40). `wfi=1` = inti diam (#30-#32), `wfi=0` = terlalu panas (#38).
- HP: di TWRP. `userdata` = golden **v12** + tambalan QuartzCore (dua blok 4 KiB, `scripts/hp/hp_patch_dsc.sh`; blok asli di `~/hp-logs/dsc-asli/`). `cache` + `boot` = **v31smp** (kernel dl52577 = CI 52577520547; cpus=4, 30 Hz, `j2_halt=300 j2_wdt=360`: kembali ke TWRP sesudah 5 menit).
- `phase4/m3/bootargs.h` di git = cpus=1, `j2_halt=14400 j2_wdt=14460`; ubah sementara saat mengemas.
- Akhiri uji lebih awal: tahan Home + Volume Down ±4 dtk.
- **Suhu: belum ada pengatur suhu/pengisian.** Terukur sesudah uji: CPU 57 C, baterai 35-36 C; puncak saat iOS berjalan tak terekam. Uji 4 inti dibatasi ±5 menit sampai pengatur suhu ada.

## Langkah berikut (urut)
1. **Volume iOS PENUH (0 blok bebas sesudah uji #31)**, 341 MB di antaranya log iOS. [dugaan] sebab Photos terpental dan Settings membeku. Buat golden v13: v12 + `scripts/patch_dsc_nogpu.py IMG --tulis` + log persisten dimatikan + ruang bebas lebih besar; tulis ke userdata (izin eksplisit), uji lagi.
   Status: paket kernel `~/hp-ready/v32smp` (log iOS dimatikan lewat ADT) siap; `root-v13j.img` SAH (sha256 e0da61ad...b082c), SUDAH ditulis 06:51; Settings/Photos belum teruji di v13. Rincian di akhir LOG.md.
2. Pengatur suhu di kernel (baca sensor CPU/baterai, turunkan beban atau akhiri uji), sebelum uji panjang.
3. Layar 60 Hz (`j2_vsync_hz=60`) dgn 4 inti; kemulusan geser.
4. Baterai di UI tak sesuai; sentuh 5 jari (DMA gagal); suara (belum ada driver audio, tombol volume tak berefek).
5. callservicesd/sharingd berulang kali dimatikan (batas memori per proses); banyak layanan `timed out connecting to identityservicesd`.
6. Cmdline maks 255 byte (kini ±240).

## Akar masalah yang sudah selesai (jangan diulang)
| Gejala | Sebab | Perbaikan |
|---|---|---|
| launchd tak menghidupkan ulang layanan; timer userland molor | `*-frequency` di ADT u32, kernel membaca 8 byte -> `mach_timebase_info` ngawur | u64 di `scripts/mkadt_j2.py` |
| mediaserverd SIGTRAP di `AudioSessionInfo::AddPropertyListener` | `/Library/Audio` (VirtualAudio.plugin) terbuang sejak golden v3 | `scripts/mkgolden_v8.sh` |
| lockdownd/wifid/mediaserverd menunggu selamanya | libMobileGestalt menunggu `IONetworkController` untuk MAC Wi-Fi | MAC sintetis di `/chosen` ADT |
| lockdownd menunggu fairplayd | fairplayd.H2 keluar tanpa perangkat keras, port tetap terdaftar | dinonaktifkan di `disabled.plist` |
| SpringBoard menunggu migrasi data | datamigrator lama/tak selesai | `LastSystemVersion` + `LastMigrationSystemVersion` di golden v5 |
| Aplikasi -> lingkaran loading -> lock screen | tak ada GPU: `MTLCreateSystemDefaultDevice` = NULL, QuartzCore memakainya tanpa cek, backboardd SIGSEGV | `scripts/patch_dsc_nogpu.py` (satu instruksi + hash halaman) |
| Inti 1-3 tak menyala (PSCI ON_PENDING) | daya inti harus dinyalakan kernel lewat SPM | `J2CPU.cpp` `j2_core_power_on()` |
| Boot pertama image baru direset WDT | penulisan jurnal HFS menahan penendang WDT | boot-arg `j2_emmc_wdt=1` |
| Panic `sleepKernel` | sistem masuk tidur | patch 4900 |
| Layar diam di logo padahal iOS siap | layar tidur; Home otomatis habis sebelum SpringBoard siap | dihitung sejak SpringBoard membuka layar (`J2Input.cpp`; belum teruji) |
| Memori habis oleh surface layar | IOMFB sel 0x31 dijawab 0 | `J2Display.cpp` menjawab 1 |

## Golden root (image `userdata`), di `~/ipsw-j2-iphone6-1/`
- **v15 `root-v15j.img`** (calon uji #35), 3885527040 B, sha256 `48fdf5a5217827f41dee7c24dad85850716c478dc557c9223cbb9c8ab10c9e55`, `scripts/mkgolden_v15.py`: v13 + 24 layanan nonaktif + dua tambalan dyld cache. `--balik` dengan `v15-blok-asli.json` mengembalikan v13 (`e0da61ad...b082c`). v14 rusak dan tidak dipakai.
- v12 `root-v12j.img`, 3885527040 B, sha256 `394ac60d909eb43f3a57e9404e0f855f994beae6705b3204965edd451ac586e5`, `scripts/mkgolden_v12.sh`: v11 (Setup dilewati, identityservicesd nonaktif) + PreferenceBundles.
- v8 `root-v8j.img`, 7588920 sektor, sha256 `5658fddcb45ee32d22003ac4b2773a15d1ae2ac795482d62a4dc5b228bda6d78`. Dibuat `scripts/mkgolden_v8.sh` (stage10). Nonaktif: fairplayd.H2, CommCenter, bluetoothd.
- Cadangan: v7 (tanpa /Library/Audio), v5. Ukuran image HARUS = `j2_emmc_len` 7588920.
- Sengaja tak ada dibanding IPSW: Setup.app, SharingViewService, AppStore, Health, FindMyiPhone, Diagnostics, PreferenceBundles (kembali sejak v12), AccessibilityBundles, sebagian besar LinguisticData, beberapa framework besar, Ringtones, PingFang. Curigai daftar ini dulu bila ada fitur yang mati.

## Alur kerja
- Repo git sendiri, bersarang di repo induk (proyek HP lain, milik pihak lain: jangan di-push). Remote kerja: `j2` = hildanku/ios-j2prime, branch `main`. `origin` = repo lama, tak dipakai.
- CI kernel: `gh workflow run xnu4903.yml -R hildanku/ios-j2prime --ref main -f machine_config=MT6737T -f kernel_config=RELEASE`. Patch: `ci/xnu4903/patches/`, sumber: `ci/xnu4903/files/`. Cek `Traceback` di log walau CI hijau.
- Unduh: `scripts/hp/dl_artifact.sh RUN kernel-MT6737T kernel-src/built/dlNNNNN/out.zip` (jalankan di latar belakang, bisa beberapa menit).
- Pack: ubah `CMDLINE` di `phase4/m3/bootargs.h` (maks 255 byte) -> `scripts/build_m3h.sh KERNEL` -> salin `phase4/m3/out/{pack_h.bin,boot_m3h_main.img}` ke `~/hp-ready/vNN`.
- HP (di TWRP): `scripts/hp/hp_flash_bootcache.sh PACK LOADER`; `J2_CONFIRM_USERDATA=ya scripts/hp/hp_write_userdata.sh IMG SHA256` (±27 menit); `adb reboot`; `scripts/hp/hp_wait_twrp.sh OUT MENIT`.
- Log HP 64 KB: sejak kernel v31, 40 KB pertama tetap dan sisanya melingkar; urutkan dgn `scripts/hp/unroll_kmsg.py`.
- Salinan userdata: `scripts/hp/hp_sync_userdata.py SALINAN.img` mengambil hanya potongan yang berubah (hanya baca).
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
