# HANDOFF - iOS di Samsung SM-G532G (J2 Prime / Grand Prime Plus)

Diperbarui 2026-12-26 (akhir sesi 5; lihat bagian 0 dulu). Bahasa kerja dengan user: **Indonesia**. Label: **[observasi]** = terukur/terbukti,
**[dugaan]** = belum terbukti. Baca juga `LOG.md` (kronologi lengkap), `PLAN.md`, `phase4/PLAN.md`, `phase4/M4-DESIGN.md`,
`phase4/M5-PLAN.md`, `phase2/FINDINGS.md`. Repo: `/home/svega/Documents/projects/code/ios-project-j2/ios-rnd-for-j2-prime`
(repo git sendiri, bersarang di repo induk `ios-project-j2`; remote `j2` = `git@github.com:hildanku/ios-j2prime.git` (PRIVATE, akun GitHub Pro via Education, dipakai untuk CI sejak 2026-12-25);
`origin` = lama `svega-labs/ios-j2prime` (kuota Actions habis). Push ke repo baru: `git push -u j2 main`. Branch `main`).

## 0. RINGKASAN SESI 5 (2026-12-26) - BACA INI DULU
**Status satu kalimat:** `launchd` ASLI iOS 12.5.8 (libxpc-1336.260.13) + dyld + libpthread kernel nyata berjalan di QEMU di atas kernel xnu-4903 kita;
ia lolos semua gerbang code signing (via pelonggaran sengaja) dan menjalankan boot task `fsck` (pid 2), yang macet di `sysctlbyname` karena BUG SAYA (sysctl terdaftar dua kali). Perbaikan sudah di patch 1800, build CI belum diuji.

**UPDATE sesi 6 (2026-12-26): run 51935301199 DIUJI** (kernel `mt6737t_sysctl.unstripped`): `fsck` tak macet lagi di sysctl [observasi]. Gerbang berikutnya, semuanya masalah ISI ROOT, bukan kernel:
1. `fsck-safe` gagal "Filesystem cannot be checked" karena `/private/etc/fstab` tak ada [observasi; fstab dengan passno 1 juga gagal, sebabnya belum diselidiki; passno 0 lolos].
2. task `fstab` (`mount -vat nonfs`) mencoba exec `/Library/Filesystems/hfs.fs/Contents/Resources/mount_hfs` (ENOENT) [observasi]. Solusi: `noauto` pada baris root.
3. Dengan `/dev/vd0 / hfs rw,noauto 0 0` (root-full3.img) semua boot task lolos; launchd menjalankan pid 2..9 dan pid 9 menunggu (kevent) sampai 240 dtk, tanpa panic [observasi]. Proses pid 9 belum diidentifikasi (ramoops terpotong).
Langkah berikut: identifikasi pid 9 / daemon berikutnya; tambah `/Library/Filesystems/hfs.fs` bila ingin `mount -uw /`. Image: `~/ipsw-j2-iphone6-1/root-full3.img`. Tidak ada git push, HP tak disentuh.

**Sesi 6 (lanjutan):** pid 9 = `/usr/libexec/keybagd --init` (boot task `keybag`) [observasi, `scripts/gdb/j2_exec.py`: hbreak di `exec_mach_imgact`, cari `executable_path=` di sekitar `imgp`; alamat dikodekan keras untuk build 51935301199;
`x0` dari gdb bertanda, perlu `& (2**64-1)`]. Urutan exec: launchd, fsck, init_data_protection, mobile_obliterator, fsck, cc_fips_test, mount, keybagd. Ia menunggu (kevent) tanpa akhir [observasi].
Dugaan: keybagd menunggu layanan IOKit `AppleKeyStore` (kernel kita tak punya IOKit userclient itu) [dugaan]. Pilihan: (a) kernel: stub AppleKeyStore; (b) root: ganti keybagd dengan Mach-O arm64 mini yang `exit(0)` (perlu toolchain/binari kecil); (c) patch string plist Boot di launchd. Menunggu keputusan user.

**Sesi 6 (opsi c dijalankan):** di `stage2/sbin/launchd` string `<string>/usr/libexec/keybagd</string>` diganti `.../nokeybg` (panjang sama; berkas disalin dulu karena hardlink ke `rootfs/`). Image `root-full4.img`.
Hasil [observasi]: launchd lewat gerbang keybag, `tzinit` abort (Abort trap: 6), "Could not bind to system logger socket", lalu **"Early boot complete. Continuing system boot."** - launchd memuat LaunchDaemons (backboardd dst.). Langkah berikut: lihat daemon apa yang jalan/crash setelah itu, mulai dari `tzinit` abort.

**Sesi 6 (tzinit):** `tzinit` abort karena [observasi] (1) `/usr/share/zoneinfo.default` tak ada di root (ditambah dari dmg; symlink `usr/share/zoneinfo -> /var/db/timezone/zoneinfo`, dir `private/var/db/timezone`), lalu (2) root **read-only** ("create_symlink ... Read-only file system") -> `libc++abi: terminating with uncaught exception of type int`.
Temuan sampingan [observasi]: symlink hasil `7zz` bersifat ABSOLUT ke `/home/svega/.../rootfs/...` (mis. `sbin/mount_hfs`, `fsck_hfs`, `newfs_hfs`, `fsck_exfat`, `fsck_msdos`) = menggantung di image; target aslinya `System/Library/Filesystems/hfs.fs/Contents/Resources/*` (terkompresi decmpfs). Dibetulkan utk hfs (extract + decmpfs + `ln -sfn`); exfat/msdos belum. Maka `fsck_hfs` BELUM PERNAH jalan; fsck hanya lolos karena passno 0.
Mencoba `mount -uw /` via fstab `/dev/vd0 / hfs rw 0 0` + `/Library/Filesystems/hfs.fs/Contents/Resources/mount_hfs` -> `/sbin/mount_hfs` (root-full7.img): `mount_hfs` jalan, lalu "GetMasterBlock: Error 16 (EBUSY) opening /dev/vd0" dan `mount()` gagal "Operation not permitted" [observasi]. Penyebab EPERM belum diketahui (kandidat: jalur update HFS/`hfs_mount` pada root, atau open EXLOCK vd0 yg sudah di-mount) [dugaan].
Pilihan: (1) kernel: mount root rw sejak awal (cari flag di `vfs_mountroot`/boot-arg) - butuh build CI; (2) selidiki EPERM lewat gdb di `mount_common`/`hfs_mount`; (3) sementara jalankan semua tanpa tulis (tzinit tetap abort, tak fatal bagi launchd).

**Sesi 6 (opsi 3, root-full8.img: fstab `rw,noauto`, tzinit abort diabaikan):** launchd stabil: "Early boot complete", memuat ~ratusan LaunchDaemons (backboardd, SpringBoard, CommCenter, powerd, logd, configd...), tanpa panic [observasi]. Hanya peringatan plist, `Could not import service` (SepUpdateTimer, iomfb_bics_daemon), `getaddrinfo` gagal (tak ada `/etc/hosts`/`/etc/services`), `/AppleInternal` tak ada. Log ramoops terbatas (~47 KB), jadi spawn daemon sesudahnya belum terlihat.
Langkah berikut [dugaan]: root hanya berisi sebagian kecil userland (`/usr/libexec` terpilih, tanpa frameworks/`/usr/lib` selain dyld+cache), jadi daemon yang di-spawn kemungkinan gagal exec/dyld; perlu cari daemon pertama yang benar-benar start (gdb `j2_exec.py`) dan tambah `/etc/{hosts,services,...}`.

**Build CI patch 2400: run 51955522868 (MT6737T RELEASE, dipush ke j2 atas izin user 2026-12-26; run 51955494537 salah input BCM2837, dibatalkan).**

**Sesi 6 (xpcproxy):** semua LaunchDaemon di-spawn lewat `xpcproxy`, yang selalu gagal ("Service could not initialize", exit 78) [observasi]. gdb (`/tmp/gd/mac2.py`, hbreak `___mac_syscall`): xpcproxy memanggil `__mac_syscall("Sandbox", 4, {pid, buf, 0x400})` dan kernel menjawab ENOPOLICY (0x67); proses lain memanggil `("Sandbox", 2, ...)` (sandbox_check) berkali-kali, juga 0x67 [observasi]. Korelasi kuat dgn kegagalan, tapi bahwa INI penyebab exit 78 belum terbukti [dugaan].
Patch baru `ci/xnu4903/patches/2400-j2-sandbox-stub.sh` (commit lokal, divalidasi hanya sintaks/penerapan di salinan mac_base.c): jawab policy "Sandbox" sukses. BELUM di-push/di-build: CI butuh `git push` ke `j2`, dan user melarang push -> MINTA IZIN USER dulu.

**Sesi 6 (hasil build 51955522868, patch 2400):** diuji di QEMU (kernel `mt6737t_sbx.unstripped`, root-full8): `xpcproxy` TETAP exit 78 untuk semua daemon (36x "Service could not initialize") [observasi]. Jadi ENOPOLICY pada "Sandbox" BUKAN (satu-satunya) penyebab; patch 2400 tetap di tree (tak berbahaya), tapi hipotesis lama gugur.
Bedah `xpcproxy` (arm64, `objdump -D -b binary -m aarch64`; file offset = vmaddr-0x100000000) [observasi]: dua titik `exit(78)`: 0x4cb8 (setelah kegagalan `xpc_connection` ke `com.apple.launchd.helper`) dan 0x6080 (string "%s cannot be run directly.", cabang `tbz w0,#0` di 0x5fcc). Pesan launchd "xpcproxy + 22564" = alamat balik 0x5824 setelah `bl 0x4b24` (pelapor error, w0=22=EINVAL, w3=1038/1043 = nomor baris) yang dicapai dari loop parse lingkungan (`strchr(entry,'=')` NULL -> 0x580c, atau kunci kosong -> 0x5800) [observasi dari disassembly; jalur mana yang benar-benar dipakai belum dikonfirmasi]. Tumpukan awal xpcproxy/launchd-spawned proses lain terlihat normal (argv/env/apple) [observasi, `/tmp/gd/stk.py`, belum disimpan].
Dugaan [belum terbukti]: xpcproxy menerima entri env tanpa '=' (mis. dari `XPC_*`/environment job launchd, atau ukuran array salah dibaca) -> EINVAL -> exit 78. Cara cek: dump `envp` xpcproxy saat jalan (gdb di VA user setelah dyld; slide PIE perlu dicari) atau `j2_systrace` untuk xpcproxy.
Skrip gdb baru: `scripts/gdb/j2_taskinfo.py`, `j2_paths.py` (alamat dikodekan keras).

**Sesi 6 - AKAR MASALAH xpcproxy exit 78 DITEMUKAN (gdb, `scripts/gdb/j2_xpcproxy.py`):** [observasi] hbreak di fungsi pelapor error xpcproxy (`base+0x4b24`; base PIE dicari dgn menelusuri rantai fp user dari `__mac_syscall("Sandbox",4)` lalu cari magic Mach-O) -> dipanggil dgn x0=2 (ENOENT), x3=291 (= baris 0x123, cocok dgn "xpcproxy + ... [291] 0x2" di log launchd). Di disassembly: `errno=0; getpwnam(UserName)` (0x53d4 `bl 0x67d4`) mengembalikan NULL dgn errno=ENOENT -> jalur 0x5eb0 -> exit(78). Penyebab: **root tak punya `/private/etc/passwd`, `master.passwd`, `group`, dst** (etc kosong), bukan kernel. (Hipotesis awal soal Sandbox/env/audit-token SALAH.)
Perbaikan [observasi]: salin `private/etc` dari dmg (`7zz x ... private/etc`; `services` terkompresi decmpfs -> `decmpfs_j2.py`), JANGAN timpa `fstab` kita; image `root-full9.img`. Hasil: "Service could not initialize" turun dari 36 ke 1; xpcproxy kini lolos getpwnam dan launchd melaporkan `Could not find and/or execute program specified by service: 2 ... /System/Library/CoreServices/SpringBoard.app/SpringBoard` dst (24x exit 78 = BINARI DAEMON TAK ADA di root: CoreServices, PrivateFrameworks/*, dll.). Sisa 1 "Unable to set current working directory ... /var/run" (MobileInternetSharing): perlu kerangka /var (`run`, `log`, `mobile`, `root`, `db`, ...).
Patch 2400 (stub Sandbox) tetap di tree; belum diketahui apakah diperlukan sekarang (kernel `mt6737t_sbx` dipakai pada uji ini) [dugaan: pemanggil lain (mis. daemon asli) mungkin butuh].
Langkah berikut: (1) kerangka /var; (2) ekstrak daemon+framework yang dibutuhkan dari dmg (dyld shared cache sudah ada; daemon di `/usr/libexec` ada ~190) - tentukan daemon minimum (mis. `configd`, `notifyd`, `cfprefsd`, `syslogd`, `backboardd`, `SpringBoard`) dan lihat daemon pertama yang benar-benar jalan; (3) utang: root rw.

**Sesi 6 - DAEMON ASLI MULAI JALAN (root-full10.img, kernel `mt6737t_sbx`):** [observasi] diekstrak 152 binari daemon yang dirujuk plist LaunchDaemons tapi belum ada (`scripts/stage_bins_j2.py`, daftar `/tmp/miss.txt` = Program/ProgramArguments[0] yang tak ada; 7zz `x ... @daftar`; decmpfs semua OK), ditambah kerangka `/var` (run, log, root, mobile, db, tmp, folders, ...). Hasil: launchd menjalankan daemon sungguhan (backboardd, SpringBoard, logd, mediaserverd, CommCenter, imagent, identityservicesd, atc, routined, syslogd, wcd, ...) dan MEREKA CRASH: SIGABRT, SIGTRAP ("sent by exc handler"), SIGSEGV, SIGBUS, exit 1, exit 190; launchd menunda respawn ("Service only ran for 0 seconds"); kernel melaporkan "Too many corpses being created" dan memorystatus. Tidak ada panic kernel.
Langkah berikut: analisis crash satu per satu mulai yang paling mungkin akibat kernel/VM (SIGSEGV/SIGBUS pada `atc`, `imagent`, `identityservicesd`; kemungkinan `PTHREAD_T_OFFSET`, instruksi tak didukung CPU, atau pager/mmap) vs. SIGABRT/exit 1 (biasanya berkas/layanan userland hilang). Alat: gdb hbreak di `exception_triage`/`sleh_synchronous` (cetak PC/ESR/FAR + proses), `j2_systrace`.

**Sesi 6 - ANALISIS CRASH DAEMON (gdb `scripts/gdb/j2_crash.py` = hbreak `exception_triage_thread`, upcb di thread+0x418, backtrace rantai fp; simbolisasi offline `scripts/dsc_symbolize_j2.py` (butuh `dsc_syms_j2.py` utk cache simbol lokal; slide shared cache dicari dgn mencocokkan byte kode di pc ke berkas cache; slide ACAK PER BOOT, sama utk semua proses dlm satu boot). Catatan: nama simbol lokal cache sering menyesatkan (nearest symbol); baca rantai, bukan offset.** [observasi]
Kelas crash (34 exception satu boot): (A) ~8x SIGABRT: `abort_message <- default_unexpected_handler <- objc_terminate <- std::__terminate <- __cxa_throw/failed_throw` (exception C++/ObjC tak tertangkap; juga dari worker libdispatch) - jenis exception tak terlihat krn stderr daemon ke /dev/null; (B) SIGTRAP `__xpc_api_misuse` dari `_xpc_connection_activate_if_needed` di CommCenter (libATCommandStudio/qmi::Client); (C) SIGTRAP ctor `AQIONodeManager` (AudioToolbox, mediaserverd) dalam `FigVAEndpointManagerCreate`; (D) SIGSEGV NULL (far=0) di IMFoundation dalam `dispatch_once` dipanggil dari FTServices (imagent/identityservicesd); (E) SIGABRT di CoreNLP/liblangid ctor; (F) **EXC_BAD_ACCESS KERN_PROTECTION_FAILURE (code0=2), 3x**: tulis di `sp-0x60` pada instruksi PERTAMA `mach_msg_overwrite` (`stp x28,x27,[sp,#-96]!`), halaman 4K sama dgn sp tapi belum pernah disentuh (pemanggil `_dispatch_mach_send_and_wait_for_reply` punya frame ~0x4120 B), ESR=0x92000047 (tulis, translation fault L3), dipanggil dari CFPrefs `sendFullyPreparedMessage` -> `xpc_connection_activate_if_needed`. Seharusnya vm_fault mengisi halaman nol; PROTECTION_FAILURE berarti entri vm_map ada tapi tak boleh ditulis (guard/prot salah) [dugaan akar: kernel/VM, belum dibuktikan].
Patch diagnostik `ci/xnu4903/patches/2500-j2-vmfault-diag.sh` (commit lokal, BELUM dipush/dibuild; belum dikompilasi): cetak pid/alamat/hasil dan entri vm_map saat vm_fault gagal. Perlu build CI + `git push` (izin user diperlukan).

**Sesi 6 - KELAS CRASH F (KERN_PROTECTION_FAILURE di stack) = BUKAN BUG KERNEL** [observasi]: patch diagnostik 2500 (build CI 51970900585, kernel `mt6737t_vmd`) menunjukkan entri vm_map di alamat fault = 16 KB `prot=0 max=7` (guard page); gdb (`scripts/gdb/j2_vmmap.py`: cari vm_map via pola `links.end==0xfc0000000`, tembus 2 tingkat thread->task->map) menunjukkan tata letak alokasi thread = `[guard 16K][stack+pthread_t 0x84000]` (sesuai libpthread-330: 512K stack + 16K pthread_t); fault selalu di guard dasar stack thread SENDIRI -> thread memakai seluruh 512K stack = STACK OVERFLOW. `scripts/gdb/j2_depth.py`: kedalaman rantai fp 1838 frame, hanya 43 return address unik, 8 teratas berulang tepat 180x = REKURSI TAK BERUJUNG userland. Siklus (proses `atc`): `-[ATDevicePairedSyncManager deviceBecameActive:]` -> `_triggerInitialSync` -> `-[ATDeviceSettings setPairingSyncCompletionTime:]` -> `-[NSUserDefaults setObject:forKey:]` -> CFPrefs (`CFPrefsSource setValue:forKey:from:` -> `sendFullyPreparedMessage` -> `xpc_connection_activate_if_needed`) -> `CFNotificationCenter` post -> observer `deviceBecameActive:` lagi.
Dugaan akar [BELUM TERBUKTI]: `cfprefsd` tak ada/tak menjawab. Fakta [observasi, trace exec 700 dtk, `scripts/gdb/j2_exec_all.py`; alamat `exec_mach_imgact` dikodekan keras per kernel, kernel vmd = 0xfffffff00741f000]: dari ~74 exec daemon asli (atc 3x, routined 3x, configd, logd, syslogd, locationd, backboardd, mediaserverd, wifid, bluetoothd, ...) TIDAK ADA `cfprefsd`, `notifyd`, `distnoted`, `securityd`, `trustd`, `powerd`. plist `com.apple.cfprefsd.xpc.daemon` ada (MachServices `com.apple.cfprefsd.daemon`, ProgramArguments `/usr/sbin/cfprefsd daemon`), binari ada. Belum diketahui kenapa launchd tak men-spawn-nya saat dicari (apakah lookup sampai ke launchd? apakah xpcproxy untuk label itu gagal?). Upaya membaca label argv xpcproxy lewat `executable_path` gagal (buffer exec tak berisi argv setelah string itu).
Langkah berikut: (1) tentukan kenapa daemon on-demand (MachServices saja) tak di-spawn: gdb di `bootstrap_look_up`/mach_msg ke launchd tidak praktis; alternatif lebih murah: jalankan `cfprefsd daemon` sebagai RunAtLoad dgn mengubah plist-nya (RunAtLoad/KeepAlive true) di root dan lihat apakah ia jalan & crash; (2) tambah `notifyd`, `distnoted` sama (cek plist); (3) pasang stderr daemon ke /dev/console agar pesan error (mis. "uncaught exception of type ...") terlihat.

**Sesi 7 (2026-12-27) - percobaan RunAtLoad + akar utang root-ro** (kernel `mt6737t_vmd`, root `root-full11.img`):
- [observasi] `scripts/plist_tweak_j2.py` mengubah plist di stage2 (RunAtLoad pada cfprefsd.xpc.daemon, notifyd, distnoted.xpc.daemon; `StandardErrorPath=/dev/console` pada 9 daemon). Berkas diganti lewat rename supaya hardlink ke `rootfs/` tak ikut berubah; asli disimpan di `plist-orig/`. Boot 240 dtk: sama seperti sebelumnya (tanpa panic; logd/backboardd/SpringBoard/mediaserverd/imagent/identityservicesd/CommCenter/atc crash). Pesan stderr daemon TIDAK muncul di konsol (hanya tzinit yg sudah tersambung ke konsol); sebabnya belum diketahui (daemon mati lewat brk/abort tanpa cetak, atau launchd gagal membuka /dev/console) [dugaan].
- [observasi] trace exec (75 exec, `j2_exec_all.py`) dengan RunAtLoad: cfprefsd/notifyd/distnoted TETAP tak pernah di-exec. `powerd` ternyata di-exec (jalur `/System/Library/CoreServices/powerd.bundle/powerd`; catatan lama 'powerd tak pernah' salah cari nama). Skrip baru `scripts/gdb/j2_exec_argv.py` mencetak argv (ip_argc@0x4c, ip_startargv@0x58) supaya label xpcproxy terlihat.
- [dibaca dari sumber, BELUM diuji] akar utang ROOT READ-ONLY: `bsd/vfs/vfs_syscalls.c:535` `#if SECURE_KERNEL ... "Release kernels are not allowed to mount / as rw" -> EPERM` (RELEASE ARM = secure_kernel; ini sumber `mount() ... Operation not permitted`), dan `vfs_rootmountalloc_internal` selalu `MNT_RDONLY|MNT_ROOTFS`. `GetMasterBlock Error 16 EBUSY` dari mount_hfs = `spec_open` -> `vfs_mountedon` (perilaku xnu asli, bukan penyebab). Patch 2600 (`ci/xnu4903/patches/2600-j2-root-rw.sh`): hapus EPERM utk MT6737T + boot-arg `j2_rootrw=1` (root rw sejak awal; tanpa boot-arg tetap ro). Rencana uji: (A) `--cmdline "... j2_rootrw=1"` lihat `j2: root dipasang rw`, apakah hfs mount rw & tzinit lolos; (B) fstab `/dev/vd0 / hfs rw 0 0` tanpa boot-arg utk jalur `mount -uw /`. QEMU `snapshot=on`, jadi tulisan virtio-blk tak mengubah image.
- Izin user 2026-12-27: 'Ya, push dan build' (push ke `j2` + CI MT6737T/RELEASE utk patch 2600 saja).
**Sesi 7 - HASIL patch 2600 (CI 52022432022, kernel `mt6737t_rw`) [observasi, QEMU]:** UTANG ROOT-RO TERATASI di QEMU.
- Uji A (`root-full11.img` + boot-arg `j2_rootrw=1`): `j2: root dipasang rw`, `hfs: mounted j2root`, tzinit tak lagi abort.
- Uji B (`root-full12.img` = fstab `/dev/vd0 / hfs rw 0 0`, TANPA boot-arg): jalur asli `mount -uw /` jalan (mount_hfs tetap mencetak `GetMasterBlock: Error 16 opening /dev/vd0` = tak fatal), tak ada lagi 'Read-only file system', 'Early boot complete' tanpa abort tzinit, jam guest bergeser ke zona LA (tzinit membuat symlink). Jadi boot-arg `j2_rootrw` TIDAK wajib; fstab rw sekarang baseline (stage2/private/etc/fstab).
- Uji P (salinan `root-persist.img`, QEMU `--vblk-persist` = tanpa snapshot, flag baru qemu-j2.py): TULISAN virtio-blk + HFS rw TERBUKTI TERSIMPAN: `7zz l` pada image sesudah boot menunjukkan `var/db/timezone/{localtime,zoneinfo}`, `var/logs/lockdownd.log`, `var/run/*`, `var/db/diagnostics/*`, dan LAPORAN CRASH `var/mobile/Library/Logs/CrashReporter/*.ips`. Itu menutup 'tulis virtio-blk belum teruji'. BELUM teruji: unmount bersih (volume tertinggal kotor; butuh fsck_hfs di HP), eMMC asli.
- **ALAT BARU: laporan crash asli.** Dengan root rw, ReportCrash menulis `.ips` lengkap (exception type, thread, register, 'Last Exception Backtrace', Binary Images dgn alamat muat nyata). Cara baca: salin image, boot `--vblk-persist`, lalu `7zz e -so IMG j2root/private/var/mobile/Library/Logs/CrashReporter/NAMA.ips`; simbolisasi kasar `python3 -I scripts/ips_sym_j2.py *.ips` (butuh /tmp/gd/dsc_syms.pkl; nama = simbol lokal terdekat, sering menyesatkan). Log daemon lain juga tersimpan (lockdownd.log dst).
- **Diagnosis crash dari .ips:** backboardd = SIGABRT oleh `-[NSAssertionHandler handleFailureInFunction:...]` di backboardd+0x1ee3c, baris 417; string deskripsi dibaca dari CFString di binari: **'No window server display found'** (JADI: tak ada layar/IOMobileFramebuffer, bukan bug kernel; sesuai butir lama 'layar/sentuh/GPU'). lockdownd = abort di liblangid via CoreNLP `NLLangid` (kemungkinan data NLP/bahasa tak ada di root; BELUM diverifikasi). logd = brk di logd+0x3fcc (belum dianalisis). mediaserverd = brk di AudioToolbox+0x3d8 (mungkin AQIONodeManager/tanpa perangkat audio, BELUM diverifikasi). SpringBoard = NSException lewat FrontBoard (belum dianalisis). DUGAAN KUAT [belum terbukti]: sebagian besar crash 'kelas A-E' bukan bug kernel melainkan sumber daya/perangkat yang tak ada: root HANYA berisi sbin/usr/System-Library-LaunchDaemons+cache, belum /System/Library/{Frameworks,PrivateFrameworks,CoreServices} bundel/resource.
- Patch 2700 (`j2_exectrace=1`, exec+argv tanpa gdb) dibuild di CI 52023630974 (bersama 2600).
- **HASIL exec trace 2700 (kernel `mt6737t_et`, root-full12, 240 dtk dan 700 dtk) [observasi]:** launchd men-spawn 56 label xpcproxy unik (62 spawn dgn respawn); `cfprefsd`, `notifyd`, `distnoted` (RunAtLoad) TIDAK PERNAH muncul, juga 20 plist autostart lain (daftar 23 tak berubah antara 240 dan 700 dtk, jadi bukan soal waktu). Sebagian punya LaunchEvents/Disabled/LimitLoadToHardware, tapi `rolld`, `mobilestoredemod`, `nebulad`, `PerfPowerServicesExtended` plist-nya polos. Penyebab BELUM diketahui. Dugaan: (a) launchd tak meload plist itu, (b) `posix_spawn` gagal sebelum exec (tak terlihat oleh 2700). Patch 2800 mencetak kegagalan posix_spawn untuk membedakan. **HASIL 2800 (CI 52028659987, `mt6737t_sf`) [observasi]:** hanya 2 `posix_spawn` gagal (HorizonSetup ENOENT; nokeybg = patch kita); TIDAK ada upaya spawn utk cfprefsd/notifyd/distnoted. Eksperimen di root-full13/15: plist BARU (label baru, MachService baru, RunAtLoad, bahkan `ProgramArguments=[/usr/sbin/syslogd]` dan salinan biner `j2cfprefsd`) juga TIDAK di-spawn; mengubah `HighWatermark` launchd 50->99 tak berpengaruh (tetap 56 label unik/62 spawn). Plist yang DIGANTI (rename) di tempat yg sama tetap dimuat. Kesimpulan: launchd tak melihat berkas baru/sebagian berkas di /System/Library/LaunchDaemons. DUGAAN KUAT [belum terbukti]: enumerasi direktori (readdir) atau lookup di HFS (hfs-407 built-in + katalog tulisan `mkhfsx_j2.py`) kehilangan sebagian entri. Patch 2900 menguji langsung di kernel. **HASIL 2900 (CI 52034518087, `mt6737t_dt`) [observasi]: dugaan readdir/lookup HFS SALAH.** Kernel menghitung `/System/Library/LaunchDaemons` = 326 entri (mode lama dan EXTENDED), 0 lookup gagal, cfprefsd/notifyd/distnoted/j2test terlihat. gdb (`scripts/gdb/j2_dirsys.py`, `j2_dirsys2.py`, `j2_bulk.py`): proses memakai `getdirentries64` dgn buffer 0x4000 dan `getattrlistbulk` (opts 8); bacaan direktori besar yg tertangkap = /usr/libexec (166) dan /usr/sbin (34).
- **TEMUAN KUNCI [observasi]: launchd mengambil definisi layanan dari `/System/Library/Caches/com.apple.xpcd/xpcd_cache.dylib`, BUKAN dari berkas plist di LaunchDaemons.** Bukti: (1) tanpa berkas itu launchd langsung exit: `pid 1 exited -- exit reason namespace 7 subcode 0x1, description No service cache` -> panic `initproc exited`; (2) semua edit plist di disk tak berefek: RunAtLoad pd cfprefsd/notifyd/distnoted, plist BARU (label baru, syslogd, salinan biner), `StandardErrorPath=/dev/console` (stderr daemon tak muncul), kunci uji `J2Probe` (tak ada peringatan 'Unknown key' padahal 30+ plist asli menghasilkannya); (3) cache berisi string cfprefsd/notifyd/distnoted/backboardd. Jadi SELURUH percobaan plist sesi 7 (RunAtLoad dst) tidak valid; plist sudah dipulihkan dari `plist-orig/`/`rootfs/` dan `xpcd_cache.dylib` dikembalikan. Baseline bersih: `root-full19.img` (fstab rw, plist asli, cache asli).
- Catatan: dgn root rw pesan lint launchd tak lagi ke konsol (soket syslog terikat) -> utk melihatnya pakai root ro (fstab `rw,noauto`, tanpa boot-arg j2_rootrw).
- PERTANYAAN TERBUKA: kenapa cfprefsd/notifyd/distnoted tak pernah di-spawn padahal ADA di cache. Ide: (a) cari tahu siapa yg melakukan lookup `com.apple.cfprefsd.daemon` dan hasilnya (gdb di mach_msg/launchd, mahal); (b) cek apakah entri cache utk 3 daemon itu ber-`LimitLoadTo...`/`Disabled`/bergantung pd hal yg tak ada (urai format cache; `strings` + hexdump di sekitar 'cfprefsd'); (c) alternatif: tambah pemanggilan langsung `cfprefsd daemon` lewat jalur lain (mis. ganti salah satu tugas Boot di plist tertanam launchd, tapi tugas Boot sinkron). Catatan: stock iOS 12 tak punya /bin/launchctl atau shell (rootfs/bin hanya df, ps), jadi introspeksi launchd lewat launchctl tak mungkin.
- Izin user 2026-12-27 (berbatas waktu): boleh `git push` ke `j2` dan menjalankan CI sendiri tanpa tanya lagi SAMPAI 09.30 WIB (2026-12-27). Setelah itu tanya lagi. Hanya push/CI; HP tetap butuh izin per langkah.
- Izin user 2026-12-27 (diperbarui, menggantikan batas 09.30 WIB): user sudah di rumah dan berkata 'kamu bebas melakukan push dan ci' -> boleh `git push` ke `j2` dan menjalankan CI `xnu4903` (MT6737T/RELEASE) tanpa bertanya, tanpa batas jam. Hanya push/CI ke `j2`; HP tetap butuh izin per langkah; operasi destruktif lain tetap tanya.

**PENTING (instruksi user saat sesi ditutup): JANGAN `git push`.** Commit dokumentasi sesi ini hanya LOKAL. Remote kerja: `j2` (`hildanku/ios-j2prime`, kini PUBLIK; CI memakai `gh ... -R hildanku/ios-j2prime`
karena `gh` default ke `origin`=svega-labs). Tanyakan user sebelum push berikutnya.

**Hasil besar sesi ini (urut):** driver virtio-blk (patch 1700, `rd=vd0`) -> image root HFSX buatan sendiri (`scripts/mkhfsx_j2.py`, tanpa mount/sudo, divalidasi `7zz`) ->
libpthread-330.250.2 kern/ dibangun ke kernel (1800) -> `launchd` + `dyld` jalan -> rantai gerbang: AMFI dyld policy (1900), xpcd_cache.dylib, platform binary (2000),
identitas code signing (2100/2200) -> `fsck` boot task dijalankan. Detail patch & pelajaran: `ci/xnu4903/PATCHES.md`. Cara membangun root & menjalankan: `ROOTFS.md`. Skrip gdb: `scripts/gdb/README.md`.

**Run CI penting (repo hildanku/ios-j2prime):** 51895888419 (virtio-blk OK) | 51904931693 (libpthread lolos build) | 51913937600 (launchd banner tampil) |
51917748558 (platform binary) | 51920713039 (csops identity) | 51926868225 (CS_VALID: launchd lolos, fsck macet) | 51931579032 (systrace) |
**51935301199 (perbaikan sysctl ganda; BELUM DIUJI: unduh `gh run download 51935301199 -R hildanku/ios-j2prime -n kernel-MT6737T`, jalankan di QEMU)**.

**Artefak lokal (di luar git):** `~/ipsw-j2-iphone6-1/{iPhone...ipsw, x/, rootfs/, stage2/, root-full2.img}`, `~/tools-7zz/7zz`, kernel `kernel-src/built/mt6737t_*.unstripped`
(terbaru: `mt6737t_tr` = systrace; SEBELUM perbaikan sysctl). Disk host sempit (~8 GB bebas).

**Permintaan user yang berlaku:** (1) sertakan screenshot QEMU (`<out>/fb.png`, 540x960) tiap kali menjalankan QEMU dan tunjukkan ke user; catatan: layar hanya berisi log kernel awal
(video console berhenti setelah `mig_table_max_displ`), output sesudahnya hanya di `console.txt` (ramoops). (2) Sub-agent boleh dipakai paralel (user menyetujui 2026-12-26).
(3) Setiap penulisan ke HP tetap butuh izin eksplisit per langkah. HP TIDAK disentuh sama sekali di sesi 5.

**Hasil sub-agent (2026-12-26):**
- Review libpthread arm64/AMFI: register x0..x5/sp cocok dengan libpthread-454/486; bit AMFI 0..5 terverifikasi (dyld-655 `dyld.cpp:66-72`); RISIKO TERBUKA `PTHREAD_T_OFFSET`
  (330.x publik=0; libpthread-454 arm64=12 KiB): bila libsystem_pthread iOS 12 arm64 memakai 12 KiB, `_pthread_wqthread` salah hitung `self` (belum teramati).
- Draf driver eMMC baca-saja: `ci/xnu4903/files/draft_emmc/{j2_emmc.c,README.md}` (CMD17 PIO, jendela sektor via boot-arg, 11 asumsi bertanda `ASUMSI Ax`; BELUM terhubung ke build/diuji).
  KOREKSI: `AGENTS.md` menyebut `fastboot boot`, tetapi jalur terbukti HP ini = TWRP `dd` ke boot(p14)/cache(p27) atau Heimdall; fastboot boot tak terbukti. `HANDOFF` baris "recovery=p17"
  meragukan (GPT: p17=keystore). AGENTS.md TIDAK diubah (milik user) - minta user memperbaikinya.

**Pelonggaran keamanan sengaja (tinjau kelak):** patch 1500, 1600, 1900, 2000, 2100, 2200 (+ PRNG lemah 0800/1000). Daftar di `ci/xnu4903/PATCHES.md`.

**Langkah berikutnya (urut):**
1. Uji build 51935301199 di QEMU (+ screenshot). Harapan: `fsck` lewat `sysctlbyname`; lihat gerbang berikutnya (kemungkinan: `fsck_hfs` pada root, `mount -uw /` (HFS rw + tulis virtio-blk BELUM teruji), `/private/var`, daemon bootstrap).
   Gunakan `j2_systrace=1` untuk membaca syscall terakhir; `scripts/gdb/` untuk analisis lebih dalam.
2. Pertimbangkan mengaktifkan kembali `hfs_sysctl_register()` (dugaan: hang lama karena pendaftaran ganda, bukan HFS).
3. Perkaya root: boleh menambah `/System/Library/*` per kebutuhan (ekstrak dengan `ROOTFS.md`). Pantau ruang disk.
4. Verifikasi/uji `PTHREAD_T_OFFSET` bila thread workqueue crash di `_pthread_wqthread`.
5. Jalur HP (butuh izin user per langkah): driver eMMC (`draft_emmc`), loader yang membawa root FS (1,4 GB+ tak muat sebagai ramdisk di RAM 832 MiB), koreksi AGENTS.md/partisi.
6. ~~UTANG ROOT READ-ONLY~~ **TERATASI di QEMU (sesi 7, patch 2600; lihat 'HASIL patch 2600')**. Sisa: unmount bersih/fsck_hfs, eMMC asli. Teks lama: **ROOT READ-ONLY.** Root HFS masuk rw tak jalan: `mount -uw /` gagal (EBUSY buka /dev/vd0 + `mount()` EPERM, lihat 'Sesi 6 (tzinit)'). Dampak: `tzinit` abort, daemon yang menulis ke /var akan gagal; akan jadi masalah besar nanti (data partition, tulis virtio-blk/eMMC, HFS rw belum teruji). Opsi: root rw sejak awal di kernel, atau gdb `mount_common`/`hfs_mount`. Juga: symlink absolut hasil 7zz (exfat/msdos) & fsck_hfs belum diuji.
7. Utang lama: PRNG sungguhan, AES constant-time, GCM/XTS/DES/RSA NULL, layar/sentuh/GPU, driver power (panic `Halt/Restart Timed Out` saat shutdown).

**Jebakan proses:** `pkill -f` membunuh shell sendiri (pakai `pgrep -x qemu-system-aar | xargs -r kill`); zsh tidak memecah variabel/meng-glob `--include=*.c` tanpa kutip; `--extra=-s` (bukan `--extra -s`);
loop tunggu CI >590 dtk dipindah ke latar belakang (jalankan ulang loop); pelacakan syscall via gdb ~1,5 dtk/syscall (pakai `j2_systrace`); `gh` perlu `-R hildanku/ios-j2prime`.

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

## 6. STATUS TERKINI (akhir sesi 3, 2026-12-25) [observasi kecuali ditandai]
- **Kernel xnu-4903 HIDUP di HP dan QEMU**: MMU, konsol ramoops, scheduler, IOKit start, `J2PlatformExpert::start provider=N51AP` OK.
- Penyebab "diam" lama = **instruksi LSE** (clang macOS default apple-m1; Cortex-A53 tak punya) -> `-mcpu=cortex-a53` di patch 0100.
- Bug GIC: xnu arm64 memakai timer FISIK (CNTP, PPI 30); init GIC dulu hanya PPI 27 -> tak ada tick. Diperbaiki di patch 0400 (BELUM diuji di HP).
- **Macet ditemukan (akhir sesi 3, lanjutan 2026-12-26) [observasi gdb di QEMU, kernel `mt6737t_kb`]**: thread utama tidur di `assert_wait(&max_cpus_initialized)`
  dalam `ml_get_max_cpus()` (dipanggil dari `commpage_populate`/`vm_resident`/`waitq`; marker `kb: vm_commpage_init` belum tercetak). Penyebab: tak ada kext AppleARMPE ->
  tak ada `IOCPUInterruptController` yang memanggil `ml_init_max_cpus()`. (vm_page_wait TIDAK pernah dipanggil; dugaan lama "kehabisan halaman" salah.)
  Bukti: gdb menulis `max_cpus_initialized=1` + `machine_info.max_cpus=1` di hit pertama `ml_get_max_cpus` -> boot lanjut melewati
  vm_shared_region_init, vm_commpage_init, OSKextRemoveKextBootstrap, arm_vm_prot_finalize sampai `kb: before read_random`.
- **Macet kedua [observasi]**: `read_random()` -> `lck_mtx_lock(prng.lock.mutex==NULL)` -> data abort FAR 0xb. Penyebab: `register_and_init_prng()` hanya dipanggil kext corecrypto
  (tak ada di xnu publik); `prng_fns`/mutex tak pernah diisi.
- **Perbaikan di repo (BELUM dibangun/diuji)**: patch `0700-j2-max-cpus.patch` (`ml_init_max_cpus(1)` di `J2PlatformExpert::start`) dan `0800-j2-prng.patch`
  (prng_fns sementara xoshiro256** di `prng_random.c` + `j2_prng_register()` dipanggil di `kernel_bootstrap_thread` sebelum `read_random`; BUKAN kriptografis,
  hanya untuk bring-up). Patch lolos `git apply` urut 0200/0500/0600/0700/0800 pada pohon bersih; blok PRNG dikompilasi terpisah dengan clang host (-Wall -Wextra bersih).
- **Hasil run CI 51825491668 (patch 0700+0800) di QEMU [observasi]**: lolos `read_random`, `vm_set_restrictions`, masuk `bsd_init` (kmeminit, kauth, procinit, bufferinit, IOKitInitializeTime, ubc_init, vfsinit, mbinit).
  Macet baru: `mbinit` -> `IOMapper::waitForSystemMapper` tidur selamanya (tak ada yang memanggil `IOMapper::setMapperRequired`). Kernel: `kernel-src/built/mt6737t_prng.unstripped`.
- **Akar masalah mbinit [observasi gdb + disassembly]**: `IOMapper::gSystem` tetap 1 (kUnknown) karena `IOPlatformExpert::start` TIDAK PERNAH jalan: `IOPlatformExpert.cpp` punya
  `#define super IOService` (baris 1869) sehingga `super::start()` di `J2PlatformExpert` = `IOService::start` (kosong). Akibatnya juga tak ada setMapperRequired, gIOInterruptControllers, dsb.
  (IOMapper::setMapperRequired protected, hanya friend IOPlatformExpert: percobaan memanggilnya langsung gagal kompilasi di run 51827512833.)
- Patch `0900-j2-real-super-start.patch`: panggil `IODTPlatformExpert::start(provider)` eksplisit. BELUM dibangun/diuji. Pelajaran: jangan pakai `super::` di kelas baru di dalam berkas xnu yang mendefinisikan makro `super`.
- Hasil run 51833813974 (patch 0900) di QEMU [observasi]: `IOPlatformExpert::start` kini jalan, tetapi `IOPMrootDomain::start` -> `read_random` -> mutex PRNG NULL (panic): PRNG harus terdaftar SEBELUM `PE_init_iokit`.
  Patch `1000-j2-prng-early.patch` memindahkan `j2_prng_register()` ke sebelum `bsd_early_init`. BELUM dibangun/diuji.
- Hasil run 51835814426 (patch 1000) di QEMU [observasi]: platform expert penuh jalan; `bsd_init` lewat kmeminit...mbinit ("mbinit: done"), knote_init, eventhandler_init, aio_init, pipeinit, pshm/psem_lock_init;
  lalu panic `pthread kernel extension not loaded (function table is NULL)` (pthread_init). Patch `1100-j2-pthread-stub.patch`: tabel pthread_functions minimal (init/hash proc no-op).
  Syscall pthread/psynch BELUM berfungsi (NULL); butuh libpthread/kern asli sebelum launchd. BELUM dibangun/diuji.
- Hasil run 51837716561 (patch 1100) di QEMU [observasi]: lolos pthread_init, select_waitq_init, nwk_wq_init, dlil_init, proto_kpi_init, socketinit; panic di `domaininit` -> `in_dinit` -> `tcp_init`
  (+0x190, `tcp_tfo_init` -> `aes_encrypt_key128`): `g_crypto_funcs == NULL` (data abort FAR 0x78 = field `ccaes_cbc_encrypt`). Kernel: `kernel-src/built/mt6737t_pth.unstripped`.
- (SELESAI, lihat bawah) kernel butuh corecrypto (kext `com.apple.kec.corecrypto` memanggil `register_crypto_functions()` dan `register_and_init_prng()`; tak ada di xnu publik).
  Pemakai: AES (tcp tfo), SHA1/SHA2/MD5/HMAC (libkern/crypto, code signing, exec), ccrng. Opsi: (A) bangun corecrypto portabel (apple-oss-distributions/corecrypto, CC_USE_ASM=0, ccaes_ltc/ccsha compact)
  ke dalam kernel + daftar tabel `crypto_functions` + cckprng asli (menggantikan PRNG sementara patch 0800); (B) tulis shim minimal sendiri (AES-CBC/ECB, SHA1/256, MD5, HMAC) - lebih cepat tetapi rawan salah.
  Selain itu masih perlu: libpthread/kern asli (psynch/bsdthread) sebelum launchd.
- **2026-12-26 TEMUAN (opsi A diblokir)**: user memilih A, tetapi (observasi) (1) `apple-oss-distributions/corecrypto` TIDAK ADA (404) dan `corecrypto` tidak ada di release.json macos-10146;
  (2) satu-satunya sumber resmi `apple/corecrypto` (main, 2026) berlisensi "CORECRYPTO INTERNAL USE LICENSE": 90 hari, internal, hanya untuk memverifikasi keamanan, DILARANG redistribusi/penggunaan lain
  -> tidak boleh dipakai membangun kernel; (3) API 2026 tak cocok dengan header 2018 di EXTERNAL_HEADERS. Belum ada kode/CI yang dijalankan untuk opsi A. Menunggu keputusan user.
  Yang SUDAH ada di pohon xnu (APSL): osfmk/corecrypto/{ccsha1,ccsha2(256),ccdigest,cchmac,ccn,ccdbrg(nisthmac),cc}.
- **2026-12-26 KEPUTUSAN: jalur hibrida** (user: "hibrida boleh"). Patch `1200-j2-crypto.sh` + `ci/xnu4903/files/j2_crypto.c` (+`j2_crypto_tables.inc` dari `scripts/gen_j2_crypto_tables.py`):
  tabel `crypto_functions` sendiri = MD5, SHA384/512, AES-ECB/CBC (128/192/256), ccrng(read_random) ditulis dari FIPS 180-4/197 + RFC 1321 (TANPA kode apple/corecrypto);
  SHA1/SHA256/ccdigest/cchmac dari xnu. Entri GCM/XTS/DES/RSA/ChaCha sengaja NULL. Didaftarkan di startup.c setelah `j2_prng_register()`, sebelum bsd_early_init.
  Uji host `ci/xnu4903/tests/run_host_test.sh` [observasi]: 2036 vektor (hashlib/openssl, ASan+UBSan) 0 gagal. Commit 07f0af8.
- **Hasil run CI 51864431939 (commit 07f0af8) di QEMU, 60 dtk [observasi]**: `tcp_init`/domaininit LOLOS; seluruh bsd_init sampai `setconf`, `J2PlatformExpert: start OK`, `!BSD`,
  lalu `Waiting on IOProviderClass=IOMedia Content=Apple_HFS` / "Still waiting for root device" (berulang). Tak ada panic. Kernel: `kernel-src/built/mt6737t_crypto.unstripped`.
  Berarti kernel butuh root device = driver blok (UFS MT6737T / atau virtio-blk di QEMU) + root FS (HFS/APFS) + gambar rootfs. Itu langkah besar berikutnya.
  Sisa utang teknis: PRNG masih xoshiro sementara (patch 0800; ganti dengan ccdrbg_nisthmac + entropi nyata); AES tidak constant-time; libpthread/kern asli (psynch/bsdthread) belum ada;
  GCM/XTS/DES/RSA NULL; peringatan "IOResources: not registry member" (hilang setelah patch 0900).
- **2026-12-26 LANGKAH ROOT DEVICE (sedang berjalan)**: temuan [observasi]: xnu 4903 publik TIDAK punya filesystem (HFS/APFS/msdos = kext terpisah) dan TIDAK punya IOMedia/IOStorageFamily,
  jadi virtio-blk saja tidak cukup. Jalur yang dipilih: root dari RAMDISK + HFS dikompilasi masuk kernel.
  - Harness: `scripts/qemu-j2.py --ramdisk IMG` (ditaruh di atas boot_args, ADT `/chosen/memory-map/RAMDisk`, cmdline `rd=md0`; `mkadt_j2.py --ramdisk PA,UKURAN`). Terverifikasi: `BSD root: md0`, mount gagal errno 19 tanpa HFS.
  - Rootfs: workflow `rootfs.yml` (hdiutil, HFS+ mentah 8 MB, /sbin/launchd uji dari `scripts/mkinit_j2.py`: Mach-O statis, write lalu exit(42)). Run 51867260694 sukses; image di `kernel-src/built/root-hfs.img` (gitignored; header 'H+' terverifikasi).
  - HFS: patch `1300-j2-hfs.sh` (hfs-407.1.3 APSL -> bsd/hfs/, glue `files/hfs/j2_hfs_glue.c`, `vfs_fsadd` setelah vfsinit). Run 51866983734 gagal 5 error kompilasi (sudah diperbaiki); run 51868059241 sukses build
    tetapi di QEMU macet di `sysctl_register_oid` setelah vfsinit [observasi: PC di _sysctl_register_oid+236]. DUGAAN (belum diverifikasi): `hfs_sysctl_register()` mendaftarkan ulang oid yang sudah auto-register -> daftar melingkar.
    Perbaikan: tidak memanggil hfs_sysctl_register() (commit terbaru). Run CI 51869795527 SEDANG BERJALAN (kernel: artefak `kernel-MT6737T`).
  - **HASIL AKHIR 2026-12-26 [observasi QEMU, run CI 51877475448, commit patch 1600]: USERLAND PERTAMA JALAN.** Konsol: `hfs: registered (built-in)`, `hfs: mounted j2root on device b(1, 0)`, `bsd_init: done`,
    `load_init_program: attempting to load /sbin/launchd`, lalu `pid 1 exited -- (signal 0, exit 42)` / panic `initproc exited ... exit status 42` = binary Mach-O uji (task "launchd", 3 halaman, PC user 0x100001020) dieksekusi sampai exit(42).
    Pesan write() ke fd 1 tidak terlihat di konsol (fd 1 mungkin belum terhubung ke console tty; BELUM diselidiki).
    Kernel: `kernel-src/built/mt6737t_hfs6.unstripped`. Jalankan: `python3 scripts/qemu-j2.py kernel-src/built/mt6737t_hfs6.unstripped --secs 60 --ramdisk kernel-src/built/root-hfs.img`.
  - Rantai perbaikan (semua patch di ci/xnu4903/patches/): 1300 HFS built-in; (hapus hfs_sysctl_register: hang sysctl_register_oid); 1400 `registerService()` pada J2PlatformExpert (IOSecureBSDRoot menunggu 30 dtk lalu NULL deref);
    1500 izinkan executable STATIS (CONFIG_EMBEDDED menolaknya di non-DEBUG; diverifikasi gdb: parse_machfile -> LOAD_FAILURE); 1600 matikan enforcement code signing (build RELEASE memakai cabang SECURE_KERNEL: konstanta 1;
    `!got_code_signatures && cs_process_global_enforcement()` -> LOAD_FAILURE). Patch taskgated lama DIBUANG: diagnosis awal salah (namespace 9 = OS_REASON_EXEC, bukan CODESIGNING; kode 1 = BAD_MACHO).
    PELONGGARAN KEAMANAN SENGAJA (sementara): 1500 dan 1600; tinjau ulang bila ingin enforcement/AMFI.
  - [observasi 2026-12-26] (a) SELESAI: kernel tidak membuka fd 0-2 untuk init (launchd asli membukanya sendiri); init uji kini `open("/dev/console",O_RDWR)` lalu write. QEMU (kernel hfs6, rootfs run 51893252309): konsol menampilkan `j2 init: userland alive (static arm64 Mach-O)` lalu exit 42. Catatan: `gh` default ke remote origin (svega-labs) -> pakai `-R hildanku/ios-j2prime`.
  - [observasi 2026-12-26] IPSW iPhone6,1 12.5.8 (16H88) diunduh dengan izin user ke `~/ipsw-j2-iphone6-1/` (di luar repo; SHA-256 cocok dengan ipsw.me). Root FS = `038-87199-058.dmg`, berisi partisi **APFS** (bukan HFS+; kernel xnu publik tak punya APFS -> ekstrak di host, lalu tumpuk ke image HFS+). 7zz 23.01 (diunduh dengan izin user ke `~/tools-7zz/`) bisa membaca APFS; berkas dikompres decmpfs tipe 4 -> `scripts/decmpfs_j2.py` memulihkannya. Terekstrak ke `~/ipsw-j2-iphone6-1/rootfs/`: `sbin/launchd` (310944 B) dan `usr/lib/dyld` (567184 B), keduanya Mach-O arm64 (launchd PIE+DYLDLINK). libSystem tidak ada di disk: ada di `dyld_shared_cache_arm64` (1,27 GB) -> tidak muat sebagai ramdisk di RAM 832 MiB XNU; butuh driver blok (virtio-blk di QEMU) SEBELUM launchd asli bisa jalan. Urutan baru: (d) sebelum (b).
  - [observasi 2026-12-26] (d-QEMU) SELESAI: driver virtio-blk (virtio-mmio v2, polling, bounce 64 KiB) = `ci/xnu4903/files/j2_vblk.c` + patch 1700. KEPUTUSAN DESAIN: bdevsw/cdevsw + devfs (`vd0`/`rvd0`) meniru memdev.c, TANPA IOStorageFamily/IOMedia (jauh lebih ringan; user menyetujui 'driver virtio-blk', pilihan tanpa IOStorageFamily saya putuskan sendiri). Aktif hanya dengan boot-arg `j2_vblk=1` (MMIO 0x0a000000 khusus QEMU virt; di HP alamat itu tak dikenal -> JANGAN set di HP). `IOFindBSDRoot` diberi cabang `rd=vd0`. QEMU: `qemu-j2.py KERNEL --vblk root-hfs.img` (snapshot=on, `-global virtio-mmio.force-legacy=false`). Hasil (CI run 51895888419, kernel `mt6737t_vblk.unstripped`): `j2_vblk: vd0 siap, transport 31, 16384 sektor`, `BSD root: vd0`, `hfs: mounted j2root on device b(1, 0)`, init uji exit 42 - TANPA ramdisk. BELUM teruji: write, transfer >64 KiB, image 1,5 GB+, banyak permintaan paralel, interupsi (polling+delay(1)). Stub `vblkrw` (read/write mentah /dev/rvd0) ENODEV.
  - [observasi 2026-12-26] Image root penuh dibuat LOKAL (Apple tak diunggah ke CI; repo privat tapi tetap dihindari): `scripts/mkhfsx_j2.py OUT.img STAGE --mkdir ...` menulis HFSX dari direktori tanpa mount/hfsprogs (dari TN1150; diverifikasi 7zz: daftar + isi cocok). Stage di `~/ipsw-j2-iphone6-1/stage` = sbin/launchd, usr/lib/dyld, System/Library/Caches/com.apple.dyld/dyld_shared_cache_arm64 (1,27 GB; magic 'dyld_v1   arm64'), dev, private/{var,etc,tmp}, symlink var/etc/tmp -> `root-full.img` (1280 MiB). QEMU `--vblk root-full.img` (kernel mt6737t_vblk): vd0 1280 MiB terpasang, HFS mount OK, kernel meng-exec launchd ASLI (task 16 halaman) lalu PANIC `Kernel instruction fetch abort`, pc=0 dari sleh_synchronous: syscall 372 `thread_selfid` -> `pthread_functions->thread_selfid` NULL (stub patch 1100). => blokade berikut = libpthread sisi kernel (psynch_*, bsdthread_*, workq_*, thread_selfid) yang NYATA. Rencana: libpthread-330.250.2 (apple-oss-distributions/libpthread, APSL) kern/ dikompilasi ke kernel.
  - [observasi 2026-12-26] libpthread kernel NYATA: patch 1800 (libpthread-330.250.2 kern/ -> bsd/pthread/lp/, 8 putaran CI: guard header bentrok dengan xnu, struct ksyn_waitq_element nyata 56 B di sys/pthread_internal.h, qos headers, cabang arm64 bsdthread_create/setup_wqthread DITULIS SENDIRI karena kern/ publik hanya x86 [belum teruji: belum ada thread dibuat], vm_fault butuh arg tag, buang pthread_kern/current_uthread ganda). Tag 330.250.2 cocok persis dengan tabel fungsi/callback xnu-4903.270.47 (dibandingkan lewat skrip). Patch 1900: dyld memanggil `__mac_syscall("AMFI", 90, args)` (nama policy diamati lewat gdb = "AMFI"); kernel menjawabnya sendiri (args[0]=input flags, args[1]=ptr output flags <- 0x7f; tata letak dari pengamatan, nilai bit dari ingatan = BELUM terverifikasi). PELONGGARAN KEAMANAN SENGAJA (seperti 1500/1600), hanya MT6737T. Hasil QEMU (CI run 51909700150, kernel mt6737t_amfi2): launchd ASLI + dyld berjalan (199 halaman), shared cache terpetakan, lalu `pid 1 exited -- exit reason namespace 7 subcode 0x1, description No service cache` (+ `vm_map_delete: ... nothing at 0x16f3d8000`). Ini kemajuan besar: dyld selesai, kode launchd sendiri sudah berjalan. LANGKAH BERIKUT: cari asal 'No service cache' (kemungkinan xpc/launchd butuh cache layanan di /var atau /System/Library/xpc; atau kegagalan syscall awal), pakai gdb pada syscall terakhir sebelum exit. Repo dijadikan PUBLIK oleh user (2026-12-26) agar menit Actions gratis (kuota privat 2811/3000 terpakai). Audit: tak ada biner/img/adt terlacak, cmdline cordon/connie ter-redact, ECID sintetis.
  - [observasi 2026-12-26] **launchd ASLI BERJALAN di QEMU** (kernel CI run 51913937600 = mt6737t_wq; image root `root-full.img` + `xpcd_cache.dylib`). Konsol: `Darwin Bootstrapper Version 6.0.0 ... libxpc_executables-1336.260.13~68/launchd/RELEASE_ARM64`, lalu `fsck: required boot task not present` -> `Boot task failed: fsck` -> launchd mematikan sistem (unmount HFS lalu panic 'Halt/Restart Timed Out' di jalur shutdown; wajar). Rantai penyebab yang diperbaiki hari ini: (1) 'No service cache' = butuh /System/Library/Caches/com.apple.xpcd/xpcd_cache.dylib; (2) launchd exit(0) = main thread pthread_exit tanpa thread workqueue; (3) workq_create_threadstack gagal karena `mach_vm_map`/`mach_vm_allocate` di kernel arm64 hanyalah STUB (mov x0,#0; ret; daftar stub: Block_*, firehose, mach_vm_map, mach_vm_allocate) -> pakai mach_vm_map_kernel/mach_vm_allocate_kernel (patch 1800). Metode: gdb hbreak pada instruksi `blr` dispatch syscall di sleh_synchronous. Review sub-agent: cabang arm64 libpthread (x0..x5, sp) cocok dengan kode Apple libpthread-454/486; bit AMFI 0..5 terverifikasi dari dyld-655 (patch 1900 kini mask 0x3f, pointer 32-bit ditangani). RISIKO TERBUKA: PTHREAD_T_OFFSET (330.x publik=0; libpthread-454 arm64=12 KiB): bila libsystem_pthread iOS 12 arm64 memakai 12 KiB, wqthread akan salah hitung 'self' (belum muncul masalah). LANGKAH BERIKUT: root harus memuat boot task launchd (/sbin/fsck, /sbin/mount, /System/Library/LaunchDaemons/*.plist, dst.) -> bangun image root jauh lebih lengkap dari IPSW (APFS ~3 GB terkompresi; disk host tinggal ~10 GB: hati-hati). Sub-agent eMMC (draf TIDAK terhubung ke build): ci/xnu4903/files/draft_emmc/{j2_emmc.c,README.md} (PIO CMD17 baca-saja, jendela sektor via boot-arg, 11 asumsi ditandai). KOREKSI PENTING dari sub-agent: AGENTS.md menyebut `fastboot boot`, tetapi jalur yang TERBUKTI untuk HP ini (Samsung) adalah TWRP `dd` ke boot (p14) dan cache (p27)/Heimdall; fastboot boot untuk HP ini tidak terbukti. HANDOFF baris 37 menyebut recovery=p17, padahal GPT menunjukkan p17=keystore (recovery entri ke-13, sektor 180224): VERIFIKASI sebelum menulis apa pun ke recovery.
  - LANGKAH BERIKUTNYA: (b) launchd/dyld/libSystem sungguhan: butuh dyld (dyld-655.1.1), libSystem/libpthread userland, dan root FS lengkap (bahan: IPSW iPhone6,1 12.5.8);
    kernel butuh libpthread kernel (psynch/bsdthread; sekarang stub patch 1100); (c) PRNG sungguhan + AES constant-time; (d) driver blok (virtio-blk dulu di QEMU, lalu UFS MT6737T) butuh IOStorageFamily-218.260.1 (APSL) di dalam kernel;
    (e) uji di HP hanya dengan izin eksplisit user (penulisan `cache`/`userdata` destruktif).
- Kesalahan proses (dicatat): loop tunggu `until ... ! pgrep -f "..."` tidak pernah selesai karena pgrep -f cocok dengan baris perintah loop sendiri; QEMU basi 4,5 jam ikut dimatikan. Jangan pakai `pgrep -f` dari dalam loop tunggu.
- Catatan alat: alamat keras (hbreak) di skrip gdb HARUS dari kernel yang sedang diuji; kernel berbeda = alamat berbeda (sempat membuang waktu).
  Setelah `read_random` kemungkinan ada masalah berikutnya (vm_set_restrictions, bsd_init, ...): ulangi siklus gdb/QEMU.
- Teknik debug yang berhasil: gdb `hbreak` di `assert_wait` (0x...ea790) mencetak event + rantai fp; `monitor pmemsave 0x43fce000 65536 "file"` dari gdb menyimpan konsol ramoops
  (tanda kutip wajib). Hati-hati: `pkill -f ...` mematikan shell sendiri; QEMU lama yang masih hidup menahan port 1234 (gdb tersambung ke QEMU basi).
- HP: di TWRP; `cache` berisi `pack_rtc.bin` (kernel run 51785571870, tanpa perbaikan GIC PPI30/log), `boot` = loader M3h (tak berubah).
  Log HP terakhir berhenti di `J2PlatformExpert: start OK` (printf belum masuk ramoops pada kernel itu; patch 0300 memperbaikinya).

## 7. LANGKAH BERIKUTNYA (urut)
0. Bangun kernel dengan patch 0700+0800 (run CI baru), uji di QEMU (`--secs 60`), baca konsol `kb:`. Lalu langkah 3 bila lolos `bsd_init`.
1. (Lama) Setelah kuota CI pulih: `gh workflow run xnu4903.yml --repo hildanku/ios-j2prime -f machine_config=MT6737T -f kernel_config=RELEASE`
   (membawa patch 0100-0600). Unduh artefak kecil: `gh run download ID --repo hildanku/ios-j2prime -n kernel-MT6737T -D DIR`
   (gh sering putus pada artefak besar 86 MB; `xnu4903-MT6737T` besar berisi log).
2. Uji QEMU: `python3 -I scripts/qemu-j2.py KERNEL --secs 60 --out /tmp/x` (ADT GIC virt otomatis; `--hp-adt` untuk ADT HP). Lihat penanda `kb:`
   untuk langkah yang macet, perbaiki. Analisis: `scripts/kdis.py KERNEL ADDR`, gdb lewat `--gdb` atau `--extra=-s`.
3. Bila QEMU melewati `bsd_init`: `scripts/build_m3h.sh KERNEL` -> pack baru; tulis ke `cache` p27 (izin user + sha256, baca-balik
   `count=ceil(N/4096)`), baca `last_kmsg`. Ini menguji GIC/timer asli HP.
4. Lalu `phase4/M6-DESIGN.md` (hasil riset sub agent): ramdisk `rd=md0` + mockfs dulu, port HFS (tak ada di xnu publik), driver MSDC,
   resource IORTC sudah dipublikasikan tetapi log menunjukkan peringatan "IOResources: not registry member" (periksa).
5. Ide percepatan CI: cache build (ccache), artefak kecil (sudah ada). QEMU tak bisa uji GIC/MSDC asli HP.

## 8. Build/CI (GitHub Actions, repo hildanku/ios-j2prime)
- Workflow `.github/workflows/xnu4903.yml` (`workflow_dispatch`: `machine_config` BCM2837|MT6737T, `kernel_config` RELEASE),
  `ci/xnu4903/build.sh`. **Runner `macos-15`** (Xcode 16, SDK 15; `macos-14` ditolak, `macos-13` antre >9 mnt). ~7-10 menit. **Kuota (repo private, Pro = 3000 mnt/bln): macOS dihitung 10x -> ~70-100 mnt kuota per build, sekitar 30-40 build/bln [dugaan dari lama build; belum diukur di akun baru].**
  Jalankan: `gh workflow run xnu4903.yml --repo hildanku/ios-j2prime -f machine_config=MT6737T -f kernel_config=RELEASE`,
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
