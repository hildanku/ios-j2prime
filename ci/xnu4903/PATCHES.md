# Rantai patch xnu-4903.270.47 untuk MT6737T (ios-j2prime)

Dijalankan berurutan oleh `ci/xnu4903/build.sh` dalam `xnu/` (`*.sh` dijalankan, `*.patch` lewat `git apply`). Hampir semua perubahan khusus port
dijaga `#if defined(ARM64_BOARD_CONFIG_MT6737T)`. Kolom **Longgar** = pelonggaran keamanan SENGAJA untuk bring-up (harus dikaji ulang sebelum
dipakai di luar eksperimen). Status per 2026-12-26.

| patch | isi | longgar | catatan |
|---|---|---|---|
| 0001-0005 | lingkungan build (BCM2837 core, assym.awk, monotonic, kdebugevents py3, availability.pl) | - | cetakan: BCM2837 = Cortex-A53 |
| 0100 | board MT6737T, GICv2, konsol ramoops, tbd_ops | - | `-mcpu=cortex-a53` (tanpa LSE) |
| 0200 | platform expert J2 (`J2PlatformExpert`) | - | |
| 0300 | offset GIC + serial | - | |
| 0400 | GIC timer fisik (PPI 30) | - | belum diuji di HP |
| 0500 / 0600 | log boot / penanda `kb:` | - | |
| 0700 | `ml_init_max_cpus` | - | |
| 0800 / 1000 | PRNG sementara (xoshiro) | **ya (lemah)** | HARUS diganti ccdrbg + entropi |
| 0900 | `IOPlatformExpert::start` memanggil super sungguhan | - | makro `super`=IOService adalah akar masalah lama |
| 1100 | tabel pthread stub | - | kini tak terpakai (digantikan 1800); fallback |
| 1200 | crypto sendiri (MD5, SHA384/512, AES ECB/CBC, ccrng) | AES tidak constant-time | tes host 2036 vektor |
| 1300 | HFS (hfs-407.1.3) built-in, tanpa IOKit | `hfs_sysctl_register` TIDAK dipanggil | dugaan akar: pendaftaran sysctl ganda (lihat 1800) |
| 1400 | `registerService()` pada J2PlatformExpert | - | |
| 1500 | izinkan Mach-O statis di RELEASE embedded | **ya** | |
| 1600 | matikan enforcement code signing (`cs_*_enable=0`) | **ya** | |
| 1700 | driver virtio-blk (`bsd/dev/j2_vblk.c`, bdevsw, `rd=vd0`, boot-arg `j2_vblk=1`) | - | hanya QEMU (MMIO 0x0a000000) |
| 1800 | libpthread-330.250.2 `kern/` dibangun ke kernel (`bsd/pthread/lp/`) | - | cabang arm64 ditulis sendiri (di-review sub-agent: cocok dengan libpthread-454/486); `mach_vm_map/allocate` -> `*_kernel` (yang asli STUB); sysctl tidak didaftar dua kali |
| 1900 | jawab `__mac_syscall("AMFI", 90)` di kernel (dyld policy) | **ya** | bit output 0..5 terverifikasi (dyld-655); tata letak argumen hasil pengamatan |
| 2000 | semua proses = platform binary (`csproc_get_platform_binary`) | **ya** | |
| 2100 | `csops(CS_OPS_IDENTITY)` tanpa cek CS_VALID | **ya** | mungkin redundan setelah 2200 |
| 2200 | `cs_blob` dianggap `CS_VALID\|CS_SIGNED` bila hook MAC tak menolak | **ya** | hash halaman tetap dicek saat page-in |
| 2300 | boot-arg `j2_systrace=1`: cetak `sys[pid] kode arg0 arg1` per syscall | - | diagnostik, tanpa efek bila boot-arg tak ada |
| 2400 | `__mac_syscall("Sandbox", ...)` dijawab sukses (call 4: string kosong ke buf; lain: 0) | **ya** | xpcproxy butuh ini; tanpa itu semua LaunchDaemon gagal (exit 78); dibuild (51955522868) & jalan di QEMU; ternyata BUKAN penyebab exit 78 (itu /etc/passwd hilang), dipertahankan, perlu tidaknya belum diketahui | **Diperbaiki sesi 7 (call 2 = sandbox_check*: tulis 0 ke slot hasil `*args[0]`; sebelumnya slot = sampah stack -> lookup/register ditolak acak).**
| 2500 | `handle_user_abort`: cetak `j2vm: pid addr type res esr fsc` + entri vm_map di alamat fault (maks 40 baris) | - | diagnostik murni; dibuild 51970900585 |
| 2600 | root bisa rw: (1) `__mac_mount` tak lagi EPERM utk `mount -uw /` pada SECURE_KERNEL; (2) boot-arg `j2_rootrw=1` -> root dipasang rw sejak awal (`vfs_rootmountalloc_internal`) | **ya** | utang root read-only; di iOS asli root ro & /var partisi terpisah, di sini satu partisi. BELUM DIBUILD/DIUJI (default tetap ro tanpa boot-arg) |
| 2700 | boot-arg `j2_exectrace=1`: tiap exec cetak `j2exec[pid]: argv0 argv1` (xpcproxy: argv1 = label launchd) | - | diagnostik, tanpa efek tanpa boot-arg; dibuild 52023630974 (jalan: 133 exec tercatat) |
| 2800 | dgn `j2_exectrace=1`: bila `posix_spawn` GAGAL cetak `j2spawn: FAIL pid err path a1` (a1 = label utk xpcproxy) | - | diagnostik; bedakan 'launchd tak mencoba spawn' vs 'spawn gagal sebelum exec'; dibuild 52028659987: hanya 2 kegagalan spawn (HorizonSetup, nokeybg), tak ada utk cfprefsd dkk |
| 2900 | dgn `j2_exectrace=1`: sebelum `bsd_utaskbootstrap` hitung isi /System/Library/LaunchDaemons via VNOP_READDIR (lama + EXTENDED) + vnode_lookup tiap nama; cetak `j2dir:` | - | diagnostik; cek dugaan readdir/lookup HFS menghilangkan entri; dibuild 52034518087: 326 entri, 0 lookup gagal (HFS sehat) |
| 3000 | boot-arg `j2_errtrace=<pid>`: cetak syscall BSD yang GAGAL milik pid itu (`j2err[pid] code err n a0 a1`, kemunculan ke-1 dan ke-2^n per (kode,err)) | - | diagnostik; utk launchd (pid 1) cari kegagalan sebelum spawn notifyd/cfprefsd; BELUM DIBUILD |
| 3100 | boot-arg `j2_exittrace=1`: cetak tiap proses yg keluar (`j2exit[pid] comm ppid xstat=0x..`; xstat=(kode<<8)\|sinyal) | - | diagnostik; pengganti 'Service exited due to ...' launchd yg tak ke konsol; BELUM DIBUILD |
| 3200 | boot-arg `j2_stderr=1` (2 = juga stdout): salin tulisan ke fd 2 semua proses ke konsol kernel `j2se[pid] teks` (<=160 B, maks 220 baris) | - | diagnostik; pesan abort_message/NSLog/assert daemon; BELUM DIBUILD |
| 3300 | thread kernel heartbeat: tiap 2 dtk (`assert_wait_timeout`, dibangunkan interupsi timer) cetak `j2hb[i] t=<ms>`, maks 90x, mulai sebelum bsd_init menunggu root; `j2_hb=0` mematikan | - | bukti tick timer/GIC di HP asli; DIBUILD+DIUJI di QEMU dan HP (28 baris j2hb selang 2001 ms). Diperluas: `j2_wdt=<detik>` = kick TOPRGU (0x1971 ke RGU+0x08) tiap 2 dtk selama <detik> dtk pertama lalu berhenti (WDT mereset kembali ke TWRP); default 0 |
| 3400 | driver blok eMMC BACA-SAJA (`files/j2_emmc.c`, MSDC0 0x11230000 PIO CMD17) + daftar setelah vblk + fallback `rd=vd0` -> `j2_emmc_lookup`. Aktif hanya dgn `j2_emmc=1 j2_emmc_off= j2_emmc_len=` (opsi `j2_emmc_selftest=N`, `j2_emmc_wdt=1`) | - | tak bisa diuji di QEMU; DIBUILD; BUKTI di HP: wtest baca/tulis/baca2 sama=1, root rw, tzinit/logd normal. Jalur TULIS CMD24 (`j2_emmc_rw=1`, `j2_emmc_wv`, `j2_emmc_wtest=N`) menyusul di berkas yg sama |
| 3500 | uji layar dari kernel: `j2_fbtest=1` -> thread memetakan FB loader (PA 0x7fafe000 540x960 ARGB8888 pitch 2160), mengisi warna penuh (merah, hijau, biru, putih, hitam, 3 dtk) lalu 8 batang warna + garis putih tepi | - | bukti scanout LK hidup & urutan kanal; BELUM DIBUILD |
| 3600 | boot-arg `j2_iotrace=1`: cetak pencarian layanan IOKit dari userland (`j2io[pid] svcs\|svc n=<jumlah> <dict>`, unik, maks 512) dan IOServiceOpen yg GAGAL (`open FAIL <kelas> type= res=`) | - | daftar kelas IOKit yg diminta backboardd/SpringBoard tapi tak ada; BELUM DIBUILD |
| 3700 | `j2_halt=<detik>`: thread kernel menjalankan `sync_internal()` + `vfs_unmountall()` (volume HFS bersih; reboot_kernel TIDAK dipakai; semua tugas DIBEKUKAN sebelum unmount krn launchd SIGBUS saat vnode root dicabut -> panic initproc sebelum unmount selesai) pd detik ke-N; `j2_hfsdirty=1`: izinkan mount rw volume HFS kotor tanpa jurnal (patch `bsd/hfs/core/hfs_vfsutils.c`, diagnostik) | - | temuan QEMU: volume rw yg dihentikan mendadak = DIRTY -> boot berikut `cannot mount dirty non-journaled volumes` (root rw gagal) / `BlockMarkFreeInternal ... unallocated blocks`; BELUM DIBUILD |
| 3800 | `j2_noswap=1`: swapfile tidak dibuat | **ya** | swapfile menghabiskan ruang root; terbukti di HP (uji #7) |
| 3900 | `j2_sigtrace=1`: cetak register + rantai frame saat proses user crash | - | diagnostik; dipakai di HP (uji #8) |
| 4000 | `j2_display=1`: `J2Display.cpp` = IOMobileFramebuffer/AppleCLCD + IOCoreSurfaceRoot di atas framebuffer loader; `j2_vsync_hz`, `j2_sfring` | **ya** | terbukti di HP: logo Apple, lalu layar "Hello" (uji #21) |
| 4100 | `j2_sbgate=<detik>`: tahan SpringBoard sampai SwapEnd pertama backboardd | - | hipotesis urutan start sudah gugur; tak dipakai |
| 4200 | `j2_xpctrace=<pid>`: cetak pesan XPC pipe proses itu + balasan launchd | - | diagnostik |
| 4300 | `j2_threaddump=<detik>` + `j2_tdevery=<detik>`: tumpukan semua thread proses utama (20 frame) | - | diagnostik; simbolkan dengan `scripts/j2td_sym.py`; satu dump penuh bisa puluhan KB log |
| 4400 | `j2_keystore=1`: `J2KeyStore.cpp` = AppleKeyStore tanpa SEP | **ya** | membuka containermanagerd/datamigrator; terbukti di HP |
| 4500 | terbitkan `IOPlatformUUID` dari `/chosen` | **ya** | tanpa ini `gethostuuid` gagal dan preferensi ByHost tak tersimpan |
| 4600 | `J2DiagData.cpp` = AppleDiagnosticDataAccessReadOnly (SysCfg kosong) | **ya** [dugaan] | SpringBoard punya thread yang menunggu layanan ini; dibuild CI 52456302174, terpakai di uji #20 dan #21 |

## Pelajaran teknis (jangan diulang)
- Di kernel arm64 `mach_vm_map` dan `mach_vm_allocate` adalah STUB (`mov x0,#0; ret`): panggilan lolos pura-pura sukses. Pakai `mach_vm_map_kernel` / `mach_vm_allocate_kernel`.
  Stub serupa: `Block_*`, `firehose_*`.
- `SYSCTL_*` di dalam kernel otomatis masuk linker set; memanggil `sysctl_register_oid` lagi membuat SLIST berputar (self-loop) dan `name2oid` berputar selamanya.
- Header libpthread `kern/` memakai guard sama dengan header xnu (`_SYS_PTHREAD_INTERNAL_H_`, `_WORKQUEUE_INTERNAL_H_`): ganti guard, jangan biarkan terlewat diam-diam.
- `kern/` libpthread publik hanya punya cabang x86 untuk `bsdthread_create` & `setup_wqthread`; arm64 harus ditulis sendiri.
- iOS 12 dyld meminta `__mac_syscall("AMFI", 90, ...)`; nama policy `"AMFI"` (bukan `"AppleMobileFileIntegrity"`).
- Properti `*-frequency` di ADT HARUS u64: `pe_identify_machine` membaca 8 byte walau size 4 (jam kernel tampak benar, tetapi `mach_timebase_info` ngawur).
- launchd (libxpc-1336.260.13) butuh: `xpcd_cache.dylib`, boot task platform binary, identitas code signing (`cs_identity_get` butuh `CS_SIGNED`).
EOF
