# CONTEXT-EXPORT - serah-terima sesi 10 (2026-12-28)

Bahasa kerja dengan user: Indonesia. Label: [observasi] = terukur, [dugaan] = belum terbukti.
Jangan menulis keterangan pribadi user di .md / commit. Commit diakhiri `Co-Authored-By: Claude Sonnet 5.5 <noreply@anthropic.com>`.

## Tujuan
iOS 12.5.8 (userland iPhone6,1) di Samsung SM-G532G (J2 Prime, MT6737T) dengan kernel xnu-4903 buatan sendiri. User ingin SEGERA sampai ke halaman utama (SpringBoard menggambar), lalu perangkat usable (sentuh dsb.). User mau dikabari hasil tiap build/uji, dan meminta riset web/forum/GitHub boleh asal TEPAT.

## Repo, CI, alat
- Repo kerja (git sendiri): `/home/svega/Documents/projects/code/ios-project-j2/ios-rnd-for-j2-prime`; remote `j2` = hildanku/ios-j2prime (push ke `j2`). Repo induk `ios-project-j2` memuat proyek lain (sweet) - hanya rujukan.
- CI: `gh workflow run xnu4903.yml --repo hildanku/ios-j2prime -f machine_config=MT6737T -f kernel_config=RELEASE`; patch di `ci/xnu4903/patches/*.sh` (dijalankan di xnu/), sumber di `ci/xnu4903/files/`; tiap patch dijaga `ARM64_BOARD_CONFIG_MT6737T` + boot-arg. Tak ada kompilator lokal untuk kernel (CI = kompilator). Validasi lokal: terapkan skrip pada salinan berkas asli di /tmp.
- Unduh: `scripts/hp/dl_artifact.sh RUN_ID kernel-MT6737T ~/qtmp/k.zip` lalu ekstrak (`python3 -I`) ke `kernel-src/built/dlNNNNN/`.
- Pack: edit `CMDLINE` di `phase4/m3/bootargs.h` (<=255 byte; kini 245), lalu `scripts/build_m3h.sh KERNEL` -> `phase4/m3/out/{pack_h.bin,boot_m3h_main.img}`; salin ke `~/hp-ready/vNN`.
- HP: `scripts/hp/hp_flash_bootcache.sh PACK LOADER` (HP di TWRP; MD5 baca-balik), `adb reboot`, lalu `scripts/hp/hp_wait_twrp.sh ~/hp-logs/last_kmsg_passNN.bin 30` (simpan last_kmsg setelah HP balik ke TWRP). last_kmsg HP hanya merekam ~64 KB PERTAMA konsol -> jaga log tetap sedikit.
- TWRP hilang? Download Mode (Vol Down+Home+Power) -> `heimdall flash --boot bahan/twrp/extracted/recovery.img --no-reboot` (sha256 df6db460...1b0); masuk TWRP: Vol Up+Home+Power.
- QEMU: `scripts/qemu-j2.py --fast`, scratch di `~/qtmp`.
- Simbolisasi/RE: `scripts/dsc_callers_j2.py IMAGE 0xADDR` (pemanggil bl); slide dyld cache = (pc setelah svc di `_mach_msg_trap`, berakhiran ...0f4) - 0x180a580f4; simbol dari `/tmp/gd/dsc_syms.pkl` (bangun ulang: `scripts/dsc_syms_j2.py`), alat `scripts/dsc_lib_j2.py` (exports/dis), `scripts/dsc_ioconnect_j2.py`.

## Aturan izin
- Boleh tanpa tanya: tulis `boot` p14 + `cache` p27 via TWRP (verifikasi by-name + MD5), push `j2`, jalankan CI.
- Tanya user SEBELUM tiap `adb reboot` (user menjawab "Ya, reboot").
- `userdata` p29: butuh konfirmasi eksplisit tiap penulisan (`J2_CONFIRM_USERDATA=ya scripts/hp/hp_write_userdata.sh IMG SHA256`).
- Jangan sentuh bootloader, recovery, modem, persist, backup. Dump perangkat, serial, artefak Apple: di luar git.
- Jangan menumpuk banyak loop `until grep` di latar belakang (user keberatan); pakai satu tunggu terbatas.

## Keadaan sekarang
- HP di TWRP dgn pack/loader v14 (userdata = golden v3 `~/ipsw-j2-iphone6-1/root-v3j.img`, sha256 659f9424...). Uji #14 selesai/dianalisis (LOG.md 'HASIL UJI HP #14').
- SESI 10: kebocoran IOSurface dianalisis (LOG.md 'sesi 10'); mitigasi cincin memori `j2_sfring=8` (patch 4000) + `soc-generation` ADT sudah di kode, cmdline `phase4/m3/bootargs.h` diperbarui (233 byte). Langkah berikut: CI -> unduh -> pack v15 -> tulis cache+boot -> tanya user -> reboot -> baca `last_kmsg_pass15.bin` (cari baris `j2sf: stat ... oldswap=`, `j2exit` jetsam/xstat=9, dan apakah bar/SpringBoard bergerak).
- Cmdline #15: `-v debug=0x14e cpus=1 serial=0 rd=vd0 j2_emmc=1 j2_emmc_off=7643136 j2_emmc_len=7588920 j2_emmc_rw=1 j2_rootrw=1 j2_halt=630 j2_wdt=690 j2_noswap=1 j2_exittrace=1 j2_display=1 j2_keystore=1 j2_sigtrace=1 j2_threaddump=300 j2_sfring=8`.
- TEMUAN UTAMA #14: kebocoran IOSurface memenuhi RAM (wired 326 MB) -> jetsam membunuh mediaserverd dkk (t=112 dtk) -> backboardd menunggu virtualframebuffer mediaserverd -> data migration/SpringBoard macet. Akar kebocoran (CA tak melepas halaman layar) belum ditemukan; mitigasi = batasi memori, bukan perbaikan akar.

## Terbukti di HP asli
Boot kernel s/d launchd asli + ~84 layanan; eMMC `vd0` rw; HFS+ berjurnal rw + `j2_halt` bersih; tanpa swap (`j2_noswap`); layar framebuffer; IOMobileFramebuffer (AppleCLCD) + IOSurface buatan sendiri -> **logo Apple + bar tampil di layar**; AppleKeyStore buatan sendiri (patch 4400) membuka containermanagerd/datamigrator; SpringBoard tidak abort lagi.

## Masalah terbuka (prioritas)
1. **Bar loading Apple diam / SpringBoard tak menggambar** (rantai penahan di bawah masih benar; akarnya kini diduga jetsam, lihat no. 2). [observasi uji #13] SpringBoard thr utama: `-[BKSSystemApplicationClient checkInAndWaitForDataMigration:]` (XPC sinkron ke backboardd). backboardd: thr `___DMCopyOrderedPluginIndentifiers_block_invoke` menunggu semaphore (balasan com.apple.datamigrator), thr lain `vfbremote_connect` (menunggu layanan virtualframebuffer coremedia di mediaserverd). mediaserverd SIGABRT. Bar = `PUIProgressWindow` milik datamigrator (BKSAlternateSystemApp); progres tak maju [dugaan: datamigrator menunggu sesuatu].
   - Pesan kernel 'denied attempt to escape CPU monitor' hanya peringatan printf (task_policy.c:2820), BUKAN penyebab abort.
   - Langkah: baca last_kmsg_pass14 -> (a) dump thread datamigrator (filter `com.apple.datam`): apa yang ditunggu; (b) stderr mediaserverd (pid bisa bukan 17, cek log exec); (c) cari tahu pemosting darwin notification `com.apple.migration.executePlugins` (datamigrator punya jalur 'Deferring plugin execution until ... arrives', pref `waitForExecutePluginsSignalMarkerPref`) - kalau datamigrator menunggu itu, kita bisa mem-posting-nya (mis. dari kernel/daemon kecil) atau mengisi pref di root; (d) bila datamigrator menunggu dependensi lain (mis. MobileGestalt/ADT, direktori container, LastSystemVersion), perbaiki di root golden v4 (perlu konfirmasi user utk menulis userdata).
2. **PRIORITAS 1 (akar terbaru): kebocoran IOSurface -> jetsam (mitigasi cincin `j2_sfring` sudah ditulis, belum diuji; akar: kenapa refcount surface halaman layar CA tak pernah 0).** CoreAnimation membuat surface baru terus (live=152, rel_ok=0, sel1=0, sel5=151, wired 326 MB), RAM habis, jetsam membunuh mediaserverd dkk. Use count halaman state (sel 0xe/0xf) sudah diterapkan tapi CA tetap tak memakai ulang. Perlu RE: `buffer_is_unused`/pelacak `buf+16` di QuartzCore & perilaku IOMFB asli (naikkan/turunkan use count saat swap/scanout?); mitigasi: surface non-wired/lazy dan batasi jumlah. Juga tambah properti ADT `/arm-io soc-generation` (MobileGestalt).
3. Kandidat perbaikan konfigurasi: MobileGestalt/ADT (display-scale, hw.product), direktori container, flag lewati setup, LastSystemVersion (lihat catatan proyek sweet).
4. CommCenter SIGSEGV (mutex NULL di ApplePDPHelperInterface; modem) - prioritas rendah.
5. Jangka panjang: driver sentuh (I2C3 0x1100f000 addr 0x20, EINT62, Zinitix BT541; lihat `TOUCH-DESIGN.md`), tombol, boot mandiri tanpa PC.

## Diagnostik tersedia (boot-arg)
`j2_sigtrace` (backtrace saat crash), `j2_threaddump=<dtk>` (nama proses di patch 4300: SpringBoard, backboardd, containermanage, com.apple.datam, mediaserverd; tangkap SEBELUM log 64 KB penuh, ~300 dtk), `j2_xpctrace=<pid>`, `j2_stderr=1/2` + `j2_sepid=<pid>`, `j2_exectrace`, `j2_exittrace`, `j2_iotrace`, `j2_sbgate` (hipotesis urutan-start sudah gugur).

## Dokumen lain
`HANDOFF.md` (bagian STATUS SEKARANG, sebagian usang: abaikan HOLD), `LOG.md` (kronologi; entri terakhir uji #14), `DISPLAY-DESIGN.md` (§7 ABI IOSurface/IOMFB iOS 12), `TOUCH-DESIGN.md`, `ci/xnu4903/PATCHES.md`.
