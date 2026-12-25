# M6 - Root device, driver eMMC, rootfs, prasyarat launchd (riset+desain, 2026-12-25)

Label: [observasi] = dibaca di source xnu-4903.270.47 (path relatif ke `kernel-src/xnu-4903.270.47/`); [dugaan] = belum terbukti.
Hanya riset: tidak ada build/HP/unduhan. Tidak menyentuh pekerjaan J2PlatformExpert.

## 0. Temuan yang mengubah rencana (baca dulu)
- [observasi] xnu publik TIDAK punya filesystem blok sama sekali: `bsd/hfs` tidak ada; `bsd/vfs/vfs_conf.c:~100-150` hanya mendaftar
  nfs/devfs/nullfs/mockfs/routefs. APFS juga tak ada (hanya hook ioctl, mis. `bsd/vfs/vfs_subr.c:3492`). Kernelcache iOS asli memuatnya
  (`strings` kernelcache.macho: `com.apple.filesystems.apfs`, `HFS+ Private Data`). Jadi "mount root HFS+" butuh kode HFS dari luar xnu.
- [observasi] xnu publik TIDAK punya IOStorageFamily: `IOMedia`/`IOBlockStorageDriver`/`IOMediaBSDClient` hanya disebut sebagai string di
  `iokit/bsddev/IOKitBSDInit.cpp`, `iokit/Kernel/IOPolledInterface.cpp`, `IOHibernateIO.cpp`; `iokit/Families/` hanya IONVRAM+IOSystemManagement.
- [observasi] Tak ada pemuat kext di kernel kita: semua kelas baru harus dikompilasi ke dalam kernel dan personality-nya ditaruh di
  `iokit/KernelConfigTables.cpp:35` (kini hanya `IOPanicPlatform`).
- [dugaan] Sumber HFS ada di repo terpisah `apple-oss-distributions/hfs` (tag era macOS 10.14, mis. hfs-407.x) dan IOStorageFamily di repo
  `IOStorageFamily` (era 10.14); butuh izin user untuk mengunduh. Tag persisnya belum diverifikasi.

## 1. Bagaimana kernel memilih/menunggu root (alur sebenarnya)
Urutan di `bsd/kern/bsd_init.c` [observasi]: `bsd_autoconf()` :851 (-> `IOKitBSDInit()` menerbitkan resource "IOBSD",
`iokit/bsddev/IOKitBSDInit.cpp:105`) -> `inittodr(0)` :923 -> loop `setconf()` :930 -> `vfs_mountroot()` :936 (gagal => ulang, `boothowto |= RB_ASKNAME`)
-> `IOSecureBSDRoot()` :957 -> `imageboot_needed()` :999 -> `bsd_utaskbootstrap()` :1025 -> `mountroot_post_hook` :1032 -> kemudian `bsdinit_task` -> `load_init_program` :1072.
`setconf()` (:1097-1126) memanggil `IOFindBSDRoot()` (`IOKitBSDInit.cpp:403`):
1. Menunggu resource IOBSD <=30 dtk (:418-427; cetak `!BSD` bila habis). 2. Membaca boot-arg `rd` atau `rootdev` (:452-456; perhatikan di CONFIG_EMBEDDED
`PE_parse_boot_argn` wajib diberi ukuran, `pexpert/gen/bootargs.c:90-93`; di sini selalu diberi `kMaxBootVar`, jadi aman).
3. Properti `/chosen` `root-matching` (XML) atau `boot-uuid` bila ada (:459-488). 4. `/chosen/memory-map` properti `RAMDisk` = dua `uintptr_t` {PA, ukuran}
-> `mdevadd(-1, ml_static_ptovirt(PA)>>12, ukuran>>12, phys=0)` (:494-503) menghasilkan `/dev/md0`. 5. Bila `rd`/`rootdev` = `mdN` (:510-547): `mdevlookup` -> **langsung
selesai tanpa menunggu service IOKit apa pun** (panic bila md belum ada, :546). 6. Selain itu: `rd=uuid`, `rd=en*`, atau nama BSD -> `IOBSDNameMatching(nama)`
(cocok properti "BSD Name" pada IOService APA SAJA, :181-196,:580). 7. Tanpa boot-arg: cocokkan `IOMedia` dengan `Content=Apple_HFS` (:586-593).
8. `waitForService(matching, 60 dtk)` berulang (`ROOTDEVICETIMEOUT` :44-50), tiap putaran gagal mencetak **"Still waiting for root device"** (:617) dan
tak pernah menyerah; hasil: nama dari `kIOBSDNameKey`, major/minor dari `kIOBSDMajorKey/MinorKey` (:659-668) -> `rootdev = makedev()`.
`vfs_mountroot` (`bsd/vfs/vfs_subr.c:1078`): `bdevvp(rootdev)`, lalu mencoba SETIAP `vfsconf` yang punya `vfc_mountroot` (:1112-1125). Panggilan ioctl DKIOC* setelah mount
(`vfs_init_io_attributes`, :3255-3380) boleh gagal (hasilnya diabaikan di :1154), kecuali `DKIOCGETBLOCKSIZE` yang dibutuhkan filesystem.
Jalur yang TIDAK layak: `rp=`/imageboot (`bsd/kern/imageboot.c:104-106`) dan `boot-ramdmg-*` (`iokit/bsddev/DINetBootHook.cpp:102-127,243`) butuh `IOHDIXController`
(kext AppleDiskImages tertutup) [observasi].
**Jebakan memori ramdisk** [observasi]: `osfmk/arm64/arm_vm_init.c:1191` memetakan hanya [akhir kernel, topOfKernelData) sebagai "Device Tree, RAM Disk, bootArgs";
sisanya masuk pool halaman bebas. Maka ramdisk WAJIB berada di dalam rentang itu (loader menghitung `topOfKernelData` di atas ADT+ramdisk, sebelum boot_args),
bukan di RAM bebas lain. Properti `/chosen/memory-map/RAMDisk` belum ada di ADT kita (`scripts/mkadt_j2.py:71` hanya membuat node `memory-map` kosong) [observasi].

### Perbandingan dan rekomendasi
| | Ramdisk RAM (`rd=md0`) | Driver eMMC (`rd=diskXsY`) |
|---|---|---|
| Kode baru | loader: entri `ramdisk` di pack + properti `RAMDisk` + naikkan `topOfKernelData`; di kernel nol | driver MSDC + lapisan blok (bagian 2), partisi, DMA/IRQ |
| Risiko | rendah; `mdevstrategy` (`bsd/dev/memdev.c:249`) sudah ada | tinggi: CMD18 belum jalan (HANDOFF 5), PIO 4 MB/s, clock/power MSDC milik kernel |
| Kapasitas | RAM XNU hanya 832 MiB; rootfs iOS (GB) + dyld cache TIDAK muat | penuh (userdata ~3,6 GiB, LOG.md:17) |
| Nilai | membuktikan jalur mount->exec->launchd lebih dulu | satu-satunya jalan ke rootfs iOS asli |
**Rekomendasi: ramdisk dulu, sebagai batu loncatan (1-2 iterasi CI), lalu driver eMMC.** Alasan: memisahkan galat (mount/exec/user-mode vs. driver perangkat keras);
`rd=md0` melewati seluruh IOKit storage; loader sudah punya pemuat pack dari eMMC. Ramdisk tidak bisa jadi rootfs akhir (ukuran).
Rencana bertingkat:
- **A (tanpa kode filesystem):** `mockfs` (`config/MASTER:124 options MOCKFS`; belum diaktifkan di `config/MASTER.arm64` :27 `FILESYS_BASE` -> tambah `mockfs` di config MT6737T).
  `mockfs_mountroot` (`bsd/miscfs/mockfs/mockfs_vfsops.c:67`) memakai perangkat root sebagai satu Mach-O dan menampilkannya sebagai `/sbin/launchd` + `/dev`
  (`mockfs_vnops.c:120-125`) [observasi]. Ramdisk = SATU Mach-O arm64 statis buatan sendiri (tanpa dyld; syscall `write`/`svc`; bangun di CI macOS), boot-args `rd=md0 -v serial=0 cpus=1`.
  [dugaan] Bug: `mockfs_fsnode.c:344-354` memakai `memdev_base<<12` sebagai alamat FISIK padahal `mdevadd(...,phys=0)` menyimpan halaman VIRTUAL; tambalan 1 baris:
  `DKIOCGETMEMDEVINFO` (`memdev.c:442`) mengembalikan `mi_mdev=FALSE` supaya mockfs memakai jalur paging biasa.
- **B (filesystem nyata):** porting HFS+ (repo hfs) ke dalam kernel; panggil `vfs_fsadd` (`bsd/vfs/kpi_vfs.c:865`) dari satu titik init (mis. setelah `vfsinit()` :725) karena tak ada kext
  loader; uji dengan ramdisk HFS+ kecil (`mkfs.hfsplus` di host). [dugaan] HFS memakai header privat xnu yang sudah ada; banyak simbol (cprotect, utf8) ada di `bsd/vfs`.
- **C:** driver eMMC + root HFS+ di `userdata` (mengikuti AGENTS.md: tanpa ubah GPT).

## 2. Driver eMMC: kelas IOKit minimum agar disk0s* muncul
Dua rute; rekomendasi **rute 2 dulu, rute 1 bila userland memerlukan IORegistry/IOMedia** [dugaan: launchd iOS dan `mount_*`/`fsck_*` terutama butuh `/dev/disk*`, bukan IORegistry].
**Rute 1 - tumpukan IOStorageFamily asli (sumber luar xnu, bagian 0):** `J2MSDCBlockDevice : IOBlockStorageDevice` (kita tulis, provider = nub `msdc0` di ADT, `scripts/mkadt_j2.py:100`)
-> `IOBlockStorageDriver` (generik, cocok via `IOProviderClass=IOBlockStorageDevice`) -> `IOMedia` (satu per perangkat penuh) -> `IOGUIDPartitionScheme` (GPT eMMC; hint `Apple_HFS` untuk
GUID tipe HFS) -> `IOMedia` per partisi -> `IOMediaBSDClient` (pasang `bdevsw/cdevsw` "disk", terbitkan `BSD Name/Major/Minor` yang dibaca `IOFindBSDRoot` :659-668).
Semua personality masuk `KernelConfigTables.cpp`. Penjelasan antarmuka berikut dari ingatan [dugaan], karena headernya tak ada di repo: kelas turunan `IOBlockStorageDevice` wajib menyediakan
`doAsyncReadWrite(IOMemoryDescriptor*, block, nblks, attrs, completion)`, `doSynchronizeCache`, `doEjectMedia`/`doFormatMedia`/`doGetFormatCapacities`/`doLockUnlockMedia` (cukup
stub `kIOReturnUnsupported`), `reportBlockSize`, `reportMaxValidBlock` (jumlah blok-1), `reportMediaState(present=true,changed)`, `reportRemovability(false)`, `reportEjectability(false)`,
`reportLockability(false)`, `reportWriteProtection(false)`, `reportPollRequirements(false,false)`, `getVendorString/ProductString/RevisionString/AdditionalDeviceInfoString`.
**Rute 2 - lapisan blok BSD mini (meniru `bsd/dev/memdev.c`) [observasi pola]:** `bdevsw_add`/`cdevsw_add_with_bdev` (`bsd/kern/bsd_stubs.c:172,306`) + `devfs_make_node` (`memdev.c:671-683`) untuk
`disk0`, `disk0sN` (N = indeks GPT, supaya `/dev/disk0s29` cocok), `d_strategy` yang membaca/menulis sektor lewat MSDC, plus satu `IOService` ringan yang membawa
properti `BSD Name`/`BSD Major`/`BSD Minor` agar `rd=disk0s29` cocok (:580). ioctl minimum (pola `memdev.c:374-460`): `DKIOCGETBLOCKSIZE` (WAJIB, `vfs_subr.c:3297`), `DKIOCGETBLOCKCOUNT`,
`DKIOCISWRITABLE`, `DKIOCGETMAXBLOCKCOUNTREAD/WRITE`, `DKIOCGETFEATURES`, `DKIOCISVIRTUAL=0`, `DKIOCISSOLIDSTATE=1`, `DKIOCSYNCHRONIZECACHE`, `DKIOCGETPHYSICALBLOCKSIZE`. Tanpa IOStorageFamily,
tidak ada `IOMedia` di registry; cukup untuk mount root dan `mount -a` iOS [dugaan].
**Yang harus disediakan driver MSDC kita (kedua rute):** inisialisasi controller+kartu sendiri (jangan menumpang state LK; clock/power MSDC0 0x11230000), mode 8-bit/HS bila ada, CMD17/18 + CMD12,
CMD23/ext-CSD (`SEC_COUNT` -> ukuran, sektor 512 B), baca (tulis bisa menyusul, root dipasang `ro` dulu), sinkron/serialisasi (satu antrean, `IOLock`), batas I/O per permintaan
(`MAXBLOCKCOUNT` kecil mis. 128 selama PIO), `Removable=false`, `Ejectable=false`, tak ada polling media. Performa: PIO CMD17 ~4 MB/s (HANDOFF 5) memuat dyld cache beratus MB sangat lambat;
rencanakan DMA (GPD/BD) + IRQ GIC SPI MSDC0 setelah rute 2 jalan. Perlu juga pembaca GPT di kernel (atau tabel partisi statis dari ADT/boot-arg) untuk rute 2.

## 3. Format rootfs IPSW iPhone6,1 12.5.8
- [observasi] `BuildManifest.plist`: `OS` = `038-87199-058.dmg` (bukan IM4P; `Personalize:false`), `StaticTrustCache` = `Firmware/038-87199-058.dmg.trustcache`, `RestoreRamDisk` = `038-87170-068.dmg`.
  Firmware IM4P (DeviceTree, kernelcache) yang sudah kita buka TIDAK terenkripsi (M4-DESIGN.md:35).
- [dugaan] Rootfs `.dmg` (UDIF) berisi **APFS** (sejak iOS 10.3 perangkat dikonversi ke APFS; kernelcache memuat kext APFS; jailbreak 5s era iOS 12 memakai snapshot rootfs APFS), kemungkinan ~75%.
  Tidak terenkripsi (enkripsi rootfs IPSW dihentikan sejak iOS 10.3; IPSW iOS 12 punya kunci hanya untuk beberapa firmware lama). Cara memastikan tanpa unduh penuh: izin user untuk
  range-request ukuran kecil (trailer `koly` + sektor awal; HFS+ = tanda `H+`/`HX` pada offset 1024, APFS = `NXSB` pada offset 32). Ukuran dmg [dugaan] 2-3 GB terdekompresi.
- Dampak: **xnu-4903 publik tidak memuat HFS maupun APFS (bagian 0)**; APFS tertutup, tidak ada sumber resmi. Jadi apa pun formatnya, rootfs di eMMC butuh filesystem yang kita port. Jalur realistis:
  (1) bila dmg APFS: konversi di host ke HFS+ (ekstrak dengan alat APFS read-only seperti apfs-fuse [dugaan], lalu `mkfs.hfsplus` + salin dengan izin/symlink/setuid; edit `/etc/fstab`
  dari `apfs` ke `hfs`; hilangkan snapshot/volume Data terpisah, `/private/var` ke partisi/direktori RW); (2) bila dmg HFS+: `dd`/`asr`-style langsung. Kedua kasus: `hfs` repo + `vfs_fsadd`.
  userdata ~3,6 GiB (LOG.md:17) untuk root+var: [dugaan] ketat, mungkin perlu memangkas isi rootfs.
- Catatan lain [dugaan]: rootfs iOS 12 diharapkan lewat trust cache statis (AMFI, tertutup); xnu publik tanpa AMFI jadi kebijakan code-signing longgar, tetapi `CONFIG_ENFORCE_SIGNED_CODE`
  (`config/MASTER.arm64:19`) tetap menuntut halaman biner valid; binari Apple bertanda tangan sehingga lolos. Entitlement (`CS_ENTITLEMENTS_VALIDATED`) tidak diset tanpa AMFI -> beberapa daemon bisa gagal.

## 4. Kebutuhan kernel dari platform sebelum launchd (prioritas)
**P0 - sudah terbukti jalan (tanpa platform driver):** konsol (ramoops), timer/GIC PPI tick, `boot_args` -> `kern.bootargs` (`bsd/kern/kern_sysctl.c:1884` memakai `PE_boot_args`), entropi awal
(`PE_get_random_seed` membaca `/chosen/random-seed`, `pexpert/gen/pe_gen.c:141`; `early_random` panic bila <64 B, `osfmk/prng/prng_random.c:384-390`; ADT kita mengisi 64 B), halaman 4K (cocok dyld cache A7).
**P1 - wajib agar boot sampai `load_init_program`:**
1. Platform expert yang cocok (`IODTPlatformExpert::probe` :1425 membandingkan `gIONameMatchKey`; `start` :108 menjalankan `PMInstantiatePowerDomains` :489 sehingga **IOPMrootDomain otomatis**).
2. `IOService::publishResource("IORTC")` + tetapkan `getGMTTimeOfDay`/`setGMTTimeOfDay` (`IOPlatformExpert.cpp:351` mengembalikan 0). Tanpa itu `IOKitInitializeTime` (`iokit/Kernel/IOStartIOKit.cpp:67`) menunggu 30 dtk lalu lanjut; waktu = epoch 0
   (cukup untuk boot; isi dari RTC PMIC MT6323 nanti atau boot-arg/ADT `/chosen`).
3. Root device (bagian 1) dan `devfs` (sudah dikonfigurasi, `FILESYS_BASE`). 4. `IOSecureBSDRoot` menunggu `IOPlatformExpert` (`IOKitBSDInit.cpp:726`); `callPlatformFunction("SecureRootName")` boleh tak didukung (default = Unsupported, abaikan).
**P2 - perlu untuk multi-core/daya (bukan syarat launchd single-core):**
- IOCPU: subclass `IOCPU` per node `cpuN` (`IOCPU::start` `iokit/Kernel/IOCPU.cpp:598`) yang memanggil `ml_processor_register` (`osfmk/arm64/machine_routines.c:985`; `ml_parse_cpu_topology` :829 sudah membaca DT `/cpus`).
  `PE_cpu_start/signal/machine_init` (`IOCPU.cpp:353-400`) memakai `cpu_id` sebagai pointer IOCPU dan **panic bila bukan IOCPU** (`PE_cpu_machine_init` :405) -> untuk core sekunder wajib `startCPU` (PSCI/SMC ATF, belum diselidiki) + IPI (GIC SGI).
  Dengan `cpus=1` [dugaan] bisa ditunda (boot CPU tak melewati `PE_cpu_machine_init`; sudah terbukti sampai panic IOPanicPlatform).
- NVRAM: `IODTNVRAM` diterbitkan hanya bila ADT punya node `/options` (`IOPlatformExpert.cpp:1506-1517`); ADT kita tak punya -> NVRAM tak ada (aman, tulis boot-args lewat NVRAM mustahil; pakai ADT/bootargs loader).
- Interrupt controller untuk perangkat (GICv2 SPI) sebagai `IOInterruptController`; saat ini `sleh_irq` mematikan semua selain PPI timer (patch 0100).
**P3 - userland butuh, tidak memblokir kernel:** `IOPlatformUUID`/serial (`IOBSDGetPlatformUUID` menunggu 30 dtk, `IOKitBSDInit.cpp:794`) -> sediakan `serial-number`/`IOPlatformUUID` di ADT/platform;
`hw.machine`/`hw.model` dari ADT (`model=iPhone6,1`, sudah); `/dev/console` lewat `vc`/FB (launchd membukanya); framebuffer/layar, sentuh, baseband tidak dibutuhkan untuk launchd.
**Langkah berikut yang disarankan (urut):** (1) platform expert + IORTC (agen utama); (2) loader: entri `ramdisk` + `RAMDisk` di ADT + `topOfKernelData`; (3) config `mockfs` + tambalan memdev; uji QEMU `rd=md0`
dengan init statis; (4) port HFS dari repo hfs + ramdisk HFS+; (5) driver MSDC (CMD18, DMA) + lapisan blok rute 2; (6) konversi rootfs ke HFS+ di host, tulis ke `userdata` (butuh izin eksplisit user).
