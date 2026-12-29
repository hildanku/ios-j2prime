# iOS R&D untuk Samsung Galaxy J2 Prime (SM-G532*)

Status 2026-12-29: **fase 0-4 sebagian besar tercapai; layar "Hello" iOS 12.5.8 tampil di HP asli.** Sisa: lewati Setup, tombol,
sentuh, SMP. Keadaan terkini: `CONTEXT-EXPORT.md`. Isi di bawah = rencana AWAL (sejarah). Semua spesifikasi di bawah
berasal dari pengetahuan umum dan HARUS diverifikasi di perangkat (Fase 0).
Bedakan selalu: *observasi* (hasil perintah di perangkat) vs *dugaan*.

Referensi: repo induk `ios-sweet` (XNU di Redmi Note 10 Pro, iOS 16.7). Driver
Qualcomm di sana tidak bisa dipakai ulang; kerangka kernel dan trik userland
(activation, HID, IOSurface, log lewat USB) bisa jadi referensi.

## Dugaan perangkat (belum diverifikasi)
- SoC MediaTek MT6737T, 4x Cortex-A53, GPU Mali-T720
- RAM ~1,5 GB, eMMC ~8 GB, layar 540x960
- Android 6.0.1 (userland 32-bit), bootloader Samsung (kemungkinan terkunci)

## Aturan kerja
- Jangan menulis ke partisi apa pun sebelum backup lengkap ada dan diverifikasi.
- Dump perangkat, nomor seri, IMEI, dan artefak Apple TIDAK masuk git
  (lihat `.gitignore` di folder ini).
- Setiap langkah destruktif (unlock bootloader, flash) dikonfirmasi dulu ke user.
- Catat hasil tiap fase di `LOG.md` (tanggal, perintah, output ringkas).

## Fase 0 - Identifikasi perangkat
Detail dan checklist: `phase0/CHECKLIST.md`.
Selesai bila: model persis, SoC, RAM, versi Android/bootloader, status OEM
unlock, dan daftar partisi sudah tercatat di `LOG.md`.

## Fase 1 - Bootloader / jalur boot kode sendiri
Keputusan lanjut/berhenti ada di sini.
1. Cek toggle "OEM unlocking" di Developer options (mungkin tersembunyi; butuh
   koneksi internet / tunggu 7 hari pada beberapa firmware).
2. Jika ada: unlock lewat download mode (Odin). Ini menghapus data.
3. Jika tidak ada: riset jalur BROM MediaTek (mtkclient). Risiko brick tinggi.
4. Sebelum apa pun: backup `preloader`, `nvram`/`nvdata`, `proinfo`, `protect*`,
   `boot`, `recovery`, dan seluruh eMMC bila memungkinkan. Simpan 2 salinan,
   verifikasi sha256.
5. Tentukan cara menjalankan kernel sendiri (boot.img dengan kernel/ramdisk
   kita lewat Odin/fastboot-like, atau chainload).

## Fase 2 - Akses debug (UART)
Tanpa log kernel, bring-up hampir mustahil.
- Cari testpoint/pad UART TX/RX/GND di PCB (cek XDA, schematic, teardown).
- Pakai USB-UART dengan level yang benar (kemungkinan 1,8 V; hati-hati 3,3 V).
- Alternatif tanpa solder: log ke framebuffer + pstore/ramoops.

## Fase 3 - Pilih versi iOS target
- Dugaan awal: iOS 9/10 armv7 (32-bit) karena RAM ~1,5 GB. iOS 16 tidak layak.
- Verifikasi: ukuran RAM nyata, apakah A53 benar-benar menjalankan AArch32 di EL0
  dalam kernel kita, dan ketersediaan sumber XNU/IPSW untuk versi itu.
- Keluaran: keputusan tertulis di `LOG.md` beserta alasan.

## Fase 4 - Bring-up kernel
1. Kernel minimal: menyala dan menulis ke UART/framebuffer.
2. Timer, interrupt controller (GIC), peta memori, SMP via PSCI.
3. eMMC (MSDC) dan mount root HFS+.
4. launchd jalan.
5. Layar, sentuhan, tombol, USB (log/jaringan seperti `sweetusb` di repo induk).
6. Rendering CPU (tanpa GPU driver) dan Springboard.

## Risiko
- Brick saat unlock/flash (Fase 1).
- Dokumentasi MediaTek tertutup; andalkan kernel source Samsung
  (opensource.samsung.com) dan device tree.
- RAM kecil dan render CPU akan lambat.
- Pekerjaan besar (perkiraan: berbulan-bulan untuk satu orang).
