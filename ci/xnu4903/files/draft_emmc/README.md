# Draf driver blok eMMC baca-saja (`j2_emmc.c`) untuk MT6737T

Status: **DRAF, belum dibangun di CI, belum dijalankan di HP, tidak dites di QEMU** (QEMU tak punya MSDC di 0x11230000).
Satu-satunya pemeriksaan yang dilakukan: `clang -fsyntax-only -Wall -Wextra` terhadap stub header host buatan sendiri (di `/tmp`,
di luar repo). Header xnu asli tak bisa dipakai di clang Linux (tipe Darwin), jadi tanda tangan fungsi diperiksa manual lewat grep
ke `kernel-src/xnu-4903.270.47` (`uio_resid/uio_offset/uiomove`, `ml_set_interrupts_enabled`, `buf_*`, `B_READ`, `EROFS`; pola `bdevsw/cdevsw`
sama dengan `j2_vblk.c`). Tidak ada berkas lama yang diubah; tidak ada perintah ke HP; tidak ada commit.

Berkas: `j2_emmc.c` (driver), `README.md` (ini). Patch integrasi **belum** ditulis sebagai berkas; rancangannya ada di bagian 5.

## 1. Rancangan singkat
- Mirip `j2_vblk.c`: `bdevsw_add` + `cdevsw_add_with_bdev`, node devfs `vd0`/`rvd0` (mode 0400), strategy sinkron di bawah satu `lck_mtx`,
  ioctl `DKIOC*` minimum (`DKIOCISWRITABLE` = 0).
- Data: satu CMD17 per sektor 512 B, polling PIO, FIFO dibaca per kata 32-bit, buffer pantul statis 512 B (`sbuf`), lalu `bcopy` ke buf.
- **Baca-saja**: strategy menolak `!(B_READ)` dengan `EROFS` SEBELUM menyentuh MMIO; `rvd0` write = `EROFS`; CMD24/CMD25 tak ada di kode.
- Aktif hanya bila `j2_emmc=1` **dan** `j2_emmc_off=<sektor>` **dan** `j2_emmc_len=<sektor>` (>0) ada (gagal tertutup bila salah satu hilang,
  atau jendela melewati ujung eMMC 15269888 sektor, atau `j2_vblk` sudah memakai nama `vd0`).
  Opsi: `j2_emmc_selftest=N` (cetak FNV N sektor pertama jendela, maks 64; format = `phase4/m3/expected_lba0_15.txt`),
  `j2_emmc_wdt=1` (kick TOPRGU tiap 64 sektor; ASUMSI A8).
- Sebelum mendaftar: log register (CFG/IOCON/PS/SDC_CFG/STS), lalu CMD13 dengan RCA=1; bila galat atau state bukan `tran` (4) -> TIDAK mendaftar
  (rd=vd0 lalu panic jelas, bukan hang). Nilai boot-arg dibaca `PE_parse_boot_argn` (nilai `int`: sektor < 2^31 cukup; eMMC ini 15269888).
- Pengaman macet: baca gagal -> hapus INT + FIFO (operasi yang sudah ada di M3c) -> coba ulang 1x; 3 sektor gagal beruntun -> `edead=1`,
  seluruh I/O berikut `EIO` tanpa menyentuh MMIO.
- Interupsi CPU dimatikan selama satu sektor (loader terbukti jalan dengan interupsi tertutup; ASUMSI A3).

## 2. FAKTA TERBUKTI (OBSERVASI, di HP kecuali dinyatakan lain)
Path relatif ke `ios-rnd-for-j2-prime/`.

| # | Fakta | Sumber |
|---|---|---|
| F1 | MSDC0 di PA `0x11230000`; offset: CFG 0x00, IOCON 0x04, PS 0x08, INT 0x0c, INTEN 0x10, FIFOCS 0x14, RXDATA 0x1c, SDC_CFG 0x30, SDC_CMD 0x34, SDC_ARG 0x38, SDC_STS 0x3c, SDC_RESP0 0x40, SDC_BLK_NUM 0x50. Dipakai loader yang membaca data benar (F9). Namun definisi offset itu disalin dari `mt_dump.c` kernel Android (berkas itu TIDAK ada di repo/mesin ini; terverifikasi hanya secara fungsional lewat hasil baca). DT HP: `msdc0@11230000`, reg size 0x1000, `interrupts` = SPI 79 (0x4f), bus-width 8. | `phase4/m3/emmc.h:8-21`; `phase4/M3-PLAN.md:6-12`; `phase2/from-twrp/device-tree/mtk-msdc.0/msdc0@11230000/{reg,interrupts,bus-width}`; `scripts/mkadt_j2.py:26,108` |
| F2 | `CMD_RAW = cmd \| rsp<<7 \| dtyp<<11 \| rw<<13 \| stop<<14 \| len<<16`; `CMD17_RAW = 0x2000891` (rsp=1 R1, dtyp=1, len=512); `CMD13_RAW = 0x8d`. | `emmc.h:31-35`; `LOG.md:294` ("CMD17_RAW 0x2000891"); `M3-PLAN.md:13-14` |
| F3 | Urutan CMD (emmc_cmd): tunggu `SDC_STS` bit0 (SDCBUSY; untuk CMD13 bit1 CMDBUSY) = 0 (maks 2.000.000 baca) -> `MSDC_INT = 0xffffffff` (W1C) -> tulis `SDC_ARG` -> tulis `SDC_CMD` -> poll `MSDC_INT` sampai bit8 CMDRDY / bit9 CMDTMO / bit10 RSPCRC (maks 4.000.000 baca) -> tulis balik bit-bit itu ke `MSDC_INT` -> baca `SDC_RESP0`. | `emmc.h:48-65` |
| F4 | Urutan baca 1 sektor (emmc_read1): `MSDC_CFG \|= bit3` (PIO); `FIFOCS \|= bit31`, tunggu bit31 turun (maks 1.000.000, lalu lanjut); `SDC_BLK_NUM = 1`; CMD17 dengan arg = LBA (kartu block-addressed); loop: baca `MSDC_INT` (bit15 DATCRC / bit14 DATTMO = galat), `n = FIFOCS & 0xff` byte terisi, baca `RXDATA` per kata selama n>=4, sampai 128 kata (anggaran 8.000.000 iterasi, tidak di-reset saat ada kemajuan); tunggu `INT` bit12 XFER (maks 1.000.000, hasil diabaikan); `MSDC_INT = 0xffffffff`. | `emmc.h:69-92` |
| F5 | Timeout HARUS berbasis jumlah iterasi baca MMIO, bukan CNTPCT (counter beku sampai CPUXGPT dinyalakan). Di kernel XNU counter sudah berjalan (loader menyalakan CPUXGPT via SMC), tetapi draf tetap memakai batas iterasi yang terbukti. | `emmc.h:39-45`; `LOG.md:323`; `HANDOFF.md:45,65`; `phase4/m3/m3h_main.c:56-72` |
| F6 | Keadaan warisan LK saat loader mulai: `MSDC_CFG=0x02000299` (bit3/PIO sudah 1), `IOCON=0`, `SDC_CFG=0x04020000` (diartikan bus 8-bit: INTERPRETASI berdasarkan pengetahuan Linux mtk-sd, bukan dari repo), `CMD13` arg `0x10000` (RCA=1) -> `R1=0x900` (state 4 = tran, ready). Loader TIDAK menginisialisasi ulang clock/pin/kartu; satu-satunya tulis ke controller: bit PIO + INT/FIFO/BLK_NUM/ARG/CMD. | `LOG.md:296-298,324`; `M3-PLAN.md:13-15,21`; `emmc.h:3-4` |
| F7 | RCA=1 juga terlihat di Android: `msdc0 select card<0x00010000>`; kartu `QN16BB` 7,28 GiB (15269888 sektor), HS400 8-bit. | `phase2/from-twrp/dmesg.txt:942,978-979`; `backups/20261225/partitions.txt:3` |
| F8 | Argumen CMD17 = LBA 512 B langsung (GPT di LBA1 "EFI PART"; pack di LBA 6701056 benar). Area pengguna terpilih (bukan boot0/boot1). | `LOG.md:297-298,356-362`; `phase4/m3/m3d_main.c:200` |
| F9 | Hash FNV (kata-32 LE) LBA 0-15 = backup; 1-2 MiB (CMD17 berulang) = backup; 4 MiB pack (8193 sektor) = header; loader Mach-O memuat 8 segmen + ADT dengan hash cocok, lalu lompat ke kernel. Tidak ada galat baca tercatat di jalur CMD17. | `LOG.md:325,333-334,361-362`; `HANDOFF.md:61,64`; `phase4/m3/expected_lba0_15.txt` |
| F10 | Kecepatan CMD17 per sektor ~0,13-0,14 ms/sektor (~3,6-4 MB/s) tanpa MMU/cache; frekuensi GPT4 13 MHz hanya DUGAAN. | `LOG.md:338-340,362` |
| F11 | CMD18 (dtyp=2, auto-stop) GAGAL: kartu mulai mengirim (R1=0xb00, state data), controller tak mengisi FIFO, `SDC_STS=1` tersangkut; CMD12 lalu gagal (kode 1) dan semua perintah berikutnya macet. Karena itu draf HANYA memakai CMD17. **Tidak ada pemulihan terbukti** dari keadaan sibuk-tersangkut. | `LOG.md:335-336,344-352`; `phase4/m3/m3c_main.c:109-166` |
| F12 | Layout partisi dari GPT cadangan: userdata (p29) = sektor 7643136..15261695 (7618560 sektor, 3,63 GiB); system p26 = 393216+6307840; cache p27 = 6701056+819200 (kini berisi pack kita); boot p14 = 212992+32768. Total 15269888 sektor. | dihitung read-only dari `backups/20261225/mmcblk0_first1MiB.bin` (header GPT + entri); `partitions.txt` cocok (p29 = 3809280 KiB) |
| F13 | WDT: loader memasang WDT keras 28 dtk dan `wdt_kick()` = tulis `0x1971` ke `RGU+0x08` (RGU 0x10212000). Kernel XNU di HP saat ini tidak mengicknya: HP reset warm ke TWRP ~28 dtk setelah loader. | `phase4/m1b/common.h:22,50`; `HANDOFF.md:44`; `LOG.md:477` |
| F14 | Di xnu: root di-mount `MNT_RDONLY` awalnya (`vfs_rootmountalloc_internal`: `mnt_flag = MNT_RDONLY \| MNT_ROOTFS`); ioctl `DKIOCGETBLOCKSIZE` wajib, lainnya boleh gagal; `PE_parse_boot_argn` mencocokkan nama persis (prefix `j2_emmc` tak bentrok dengan `j2_emmc_off`). Cabang `rd=vd0` di patch 1700 memanggil `j2_vblk_lookup()`. | `kernel-src/.../bsd/vfs/vfs_subr.c:1005-1010,1108-1170,3297`; `pexpert/gen/bootargs.c:85-170`; `ci/xnu4903/patches/1700-j2-virtio-blk.sh:22-32` |
| F15 | GIC HP: patch 0100/0400 hanya mengaktifkan PPI timer di `GICD_ISENABLER0`; `sleh_irq` mematikan sisanya. | `ci/xnu4903/patches/0100-mt6737t-board.patch:233-246`; `0400-j2-gic-ptimer.patch` |

Catatan F12: entri GPT ke-13 = recovery (sektor 180224, 32768 sektor) dan ke-14 = boot; `HANDOFF.md:37` menulis "recovery=p17", yang tidak cocok dengan GPT/partitions.txt (p17 = keystore) -- periksa sebelum menulis apa pun ke recovery (draf ini tidak menyentuhnya).

## 3. ASUMSI (tidak terbukti; semua ditandai `ASUMSI Ax` di kode)
| ID | Asumsi | Mengapa belum terbukti / akibat bila salah |
|---|---|---|
| A1 | `ml_io_map(0x11230000, 0x1000)` (VM_WIMG_IO, `osfmk/arm64/machine_routines.c:1160`) menghasilkan pemetaan device yang berfungsi untuk akses 32-bit pada titik `bsd_init` (setelah HFS). | Di HP, MSDC hanya pernah diakses dengan MMU mati. `ml_io_map` baru terbukti di QEMU (virtio-mmio). Salah -> data abort/panic saat probe (terlihat di ramoops). |
| A2 | Keadaan controller+kartu warisan LK (clock, pin, mode bus/timing/tuning, RCA=1, state tran) masih utuh ketika `bsd_init` berjalan; tak ada kode di antara loader dan kernel yang menyentuh MSDC0 (tak ada kext/driver MSDC di kernel; ATF/SMC tak menyentuh). Selang waktu = beberapa detik boot kernel. | Loader membaca langsung setelah LK. Salah -> CMD13 gagal -> driver tak mendaftar (aman). |
| A3 | Mematikan interupsi CPU selama 1 sektor perlu/aman untuk mencegah FIFO meluap; tidak diketahui apakah FIFO PIO MSDC menghentikan clock bus saat penuh. | Loader jalan dengan DAIF tertutup (tanpa interupsi) -> kondisi itu yang terbukti. Worst-case jalur galat bisa menahan interupsi hingga beberapa detik (anggaran spin 8 juta baca). |
| A4 | Tidak ada interupsi MSDC (SPI 79) yang sampai ke CPU: `MSDC_INTEN` (0x10) tak pernah dibaca/ditulis oleh loader, nilainya dari LK tak diketahui; kita bergantung pada GIC xnu yang hanya mengaktifkan PPI timer (F15) dan `sleh_irq` yang menutup sisanya. | Salah -> badai IRQ SPI. Dugaan kecil karena GICD SPI tak diaktifkan xnu; tetapi kondisi GICD yang ditinggalkan LK/ATF belum dicatat. |
| A5 | Konteks kernel normal (preemption, mutex tidur) tidak mengganggu satu sektor PIO; HFS meminta I/O 512 B-kelipatan dan `bcopy` dari `sbuf` aman (tak ada DMA, tak ada masalah cache). | PIO murni CPU -> koherensi tak jadi masalah; tetapi belum diuji bersama VM/ubc nyata. |
| A6 | Coba-ulang 1x setelah (hapus INT + FIFO clear) membantu galat data sesaat. TIDAK ada reset controller (bit reset MSDC_CFG tak terdokumentasi di repo; sengaja tidak dikarang). | Pemulihan dari "tersangkut sibuk" tak terbukti (F11). Karena itu ada pengaman `edead` + baca-saja. |
| A7 | Bit INT_XFER (12), INT_DATTMO (14), INT_DATCRC (15) bermakna seperti di `emmc.h`. Jalur galat DATCRC/DATTMO tak pernah terpicu di HP; XFER tak pernah terbukti benar-benar terset (tunggunya dibatasi lalu diabaikan). | Hanya mempengaruhi deteksi galat, bukan pembacaan normal. |
| A8 | `j2_emmc_wdt=1`: tulis `0x1971` ke `RGU+0x08` dari kernel memperpanjang WDT seperti di loader. Efek perpanjangan loader belum diverifikasi terpisah (loader selalu diakhiri reset WDT yang disengaja). Memetakan RGU lewat `ml_io_map(0x10212000,0x1000)` juga ASUMSI. | Mengicknya hanya selama kemajuan I/O eMMC; kernel macet total tak lagi di-reset kalau I/O terus jalan. Default MATI. |
| A9 | Aksi `DKIOCISWRITABLE = 0` + root `MNT_RDONLY` membuat HFS (hfs-407.1.3 kita) mount tanpa menulis; `mount -uw /` oleh launchd akan GAGAL (EROFS pada flush volume header) -- diinginkan di tahap uji. Perilaku `hfs_mountfs` pada perangkat read-only belum diperiksa (sumber HFS tidak ada lokal; di-clone saat CI). | Mount gagal -> kernel loop "Still waiting"/panic; tidak merusak eMMC. |
| A10 | Pembacaan `rvd0` memegang `elock` selama `uiomove` (copyout bisa tidur); aman selama tak ada pagein dari perangkat ini. | Belum diuji. |
| A11 | Ukuran total eMMC 15269888 sektor (batas validasi jendela) -- ini OBSERVASI (F7/F12), dicantumkan karena nilainya dikodekan keras. | - |

## 4. Risiko di HP dan mengapa baca-saja menguranginya
- **Tidak ada jalur tulis ke kartu**: `strategy` menolak tulis dengan `EROFS` sebelum MMIO; CMD24/25 tak ada; tulis MMIO yang dilakukan hanya ke register
  controller (CFG bit PIO, INT W1C, FIFOCS clear, BLK_NUM, ARG, CMD) -- semuanya sama dengan loader terbukti yang hanya membaca. Jadi isi eMMC
  (userdata, system, backup) tidak bisa berubah akibat driver ini; kemungkinan terburuk ialah controller macet (perlu reset WDT/cabut baterai) atau panic kernel.
- Risiko nyata: (1) A1: data abort pada akses pertama; (2) A2: keadaan LK sudah berubah; (3) controller tersangkut sibuk (pola F11) -> semua baca gagal,
  `edead` setelah 3 kegagalan, tetapi pemulihan tidak ada; (4) interupsi tertutup lama pada jalur galat (A3); (5) WDT 28 dtk (F13) memotong uji panjang;
  (6) kernel panic saat `rd=vd0` tetapi perangkat tak terdaftar (disengaja, jelas di log).
- Kecepatan ~4 MB/s (F10): HFS mount cepat, tetapi memuat dyld cache 1,27 GB ~5 menit -- jauh di atas WDT 28 dtk; butuh A8 atau kick lain.
- Tulis eMMC oleh sumber lain tak mungkin dari driver ini; namun PERUBAHAN yang diperlukan untuk menguji (kernel baru + CMDLINE baru) berarti menulis ulang
  `boot` (p14) dan `cache` (p27) -- lihat bagian 6.

## 5. Rancangan integrasi (BELUM dibuat; butuh izin mengubah berkas repo)
Patch baru `1710-j2-emmc.sh` (pola `1700-j2-virtio-blk.sh`), tanpa mengubah 1700:
1. `cp files/draft_emmc/j2_emmc.c bsd/dev/j2_emmc.c`; tambah `bsd/dev/j2_emmc.c standard` ke `bsd/conf/files`.
2. Di `bsd/kern/bsd_init.c`, sesudah baris `j2_vblk_register` (dalam `#if defined(ARM64_BOARD_CONFIG_MT6737T)`): `{ extern int j2_emmc_register(void); (void)j2_emmc_register(); }`.
3. Di `iokit/bsddev/IOKitBSDInit.cpp` (cabang `/* j2-vblk */` hasil patch 1700): setelah `dev_t vdev = j2_vblk_lookup();` tambah
   `if (vdev == (dev_t)-1) { extern dev_t j2_emmc_lookup(void); vdev = j2_emmc_lookup(); }` dan ubah teks panic agar menyebut j2_emmc.
4. Boot-arg di CMDLINE loader (`phase4/m3/bootargs.h:66`, string dikompilasi ke loader): mis. `-v debug=0x14e cpus=1 serial=0 j2_emmc=1 j2_emmc_off=<A> j2_emmc_len=<B> rd=vd0`.
   QEMU: jangan pernah mengaktifkan `j2_emmc` (tak ada MSDC di 0x11230000 pada mesin `virt`); tanpa boot-arg fungsi langsung `return 0`.

## 6. Rencana uji (belum ada yang dijalankan; setiap langkah menunggu persetujuan pengguna)
Aturan proyek: setiap tulis ke HP butuh izin eksplisit (`HANDOFF.md:18-20`); tidak menyentuh `userdata`/`system`/bootloader/recovery/modem/persist.
**Catatan penting tentang "fastboot boot":** untuk HP ini (Samsung, LK MediaTek) TIDAK ada bukti `fastboot boot` bekerja. Seluruh jalur yang terbukti memakai TWRP `dd`
ke `boot` p14 + `cache` p27 atau Heimdall `--boot` (`HANDOFF.md:46-57`); `AGENTS.md` induk menyebut `fastboot boot` untuk proyek Xiaomi sweet yang berbeda. Jadi
"tanpa menulis partisi" BELUM bisa dijamin untuk HP ini; pilihan realistis: tulis hanya `boot` + `cache`, dua partisi yang sudah menjadi lahan uji
(ext4 cache sudah tertimpa, backup di `backups/cache/`; Android tidak boot sementara itu). Pemulihan keras tetap: Download mode + Heimdall recovery TWRP.

Urutan aman (tiap tahap lebih berisiko dari sebelumnya; berhenti bila ada anomali):
0. **Host saja** (tanpa HP/CI): tinjau kode; opsional uji logika `em_read1`/`em_read_sector` di host dengan model register MSDC palsu (belum ditulis).
1. Patch integrasi (bagian 5) -> build CI (butuh izin) -> kernel baru; uji QEMU TANPA boot-arg `j2_emmc` untuk regresi (hasil harus sama dengan sekarang: `j2_vblk` tetap jalan).
2. **T1 -- hanya CMD13 + 16 sektor awal** (padanan persis M3 langkah 1): CMDLINE `... j2_emmc=1 j2_emmc_off=0 j2_emmc_len=16 j2_emmc_selftest=16` TANPA `rd=`.
   Kernel akan menunggu root device sampai WDT 28 dtk mereset; baca `last_kmsg` dari TWRP (read-only). Lulus bila: baris `MSDC_CFG=...` sama dengan acuan F6, `CMD13 err=0 R1=0x900`,
   16 hash sama dengan `phase4/m3/expected_lba0_15.txt`. Gagal pada A1 -> panic di ramoops (aman).
3. **T2 -- jendela userdata, 64 sektor** `j2_emmc_off=7643136 j2_emmc_len=64 j2_emmc_selftest=64`: bandingkan hash dengan pembacaan baca-saja dari TWRP
   (`adb exec-out dd if=/dev/block/mmcblk0p29 bs=512 count=64 | ...` -> FNV di host; ini perintah adb ke HP, butuh izin). Uji juga baca ulang untuk konsistensi.
4. **T3 -- jalur blok**: `rd=vd0` dengan jendela userdata penuh (`off=7643136 len=7618560`): userdata masih Android (bukan HFS), jadi `hfs_mountroot` HARUS gagal;
   yang diamati: `j2_emmc: vd0 siap`, `BSD root: vd0`, pembacaan awal volume header sebagai strategy B_READ, tanpa satu pun permintaan tulis. Ini menguji ioctl+strategy tanpa root HFS.
5. **T4 -- root HFS sungguhan** butuh menulis image rootfs ke `userdata`: LANGKAH DESTRUKTIF (menghapus Android), di luar lingkup draf ini; hanya setelah T1-T3 lulus
   dan atas persetujuan eksplisit pengguna per langkah (nama partisi, ukuran, sha256, baca-balik). Gunakan `j2_emmc_wdt=1` atau kick lain (A8).
Setelah tiap uji: kembalikan `boot` ke loader M3h/TWRP seperti pola sekarang; catat hasil di `NOTES.md`/`HANDOFF.md` (hanya oleh sesi yang diizinkan mengubah berkas).

## 7. Yang harus dikonfirmasi pengguna sebelum apa pun dijalankan di HP
1. Apakah `fastboot boot` benar-benar tersedia di SM-G532G? Bila tidak, setujukah menulis ulang `boot` p14 dan `cache` p27 untuk setiap iterasi uji (dan untuk T1-T3 saja)?
2. Persetujuan build CI baru (kuota Actions) dan patch 1710 (mengubah `bsd_init.c`/`IOKitBSDInit.cpp` hasil patch lama; berkas repo baru).
3. Nilai CMDLINE uji (`j2_emmc_off/len`, apakah `j2_emmc_wdt=1` boleh dipakai pada T3).
4. Izin menjalankan `adb` baca-saja (dd userdata 32 KiB, `cat /proc/last_kmsg`) untuk membandingkan hash.
5. Bahwa T4 (menulis rootfs ke `userdata`, menghapus Android) tetap perlu keputusan dan persetujuan terpisah per langkah (AGENTS.md: konfirmasi tiap langkah destruktif).
6. Kebijakan privasi: log uji hanya memuat register dan hash FNV (tanpa isi sektor); serial HP/IMEI/dump TIDAK boleh disalin ke berkas atau commit.
