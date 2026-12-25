# M1b - uji boot AArch64 dengan umpan balik tanpa layar (dibangun, BELUM di-flash)

Alasan: M1 (hanya layar) dua kali menghasilkan layar hitam dan tidak bisa
membedakan "image ditolak" dari "jalan tapi tidak tampil". M1b menulis log ke
RAM (ramoops), memicu reset warm, lalu memuat TWRP; log dibaca dari TWRP.

## Alur
1. LK memuat "kernel" = blob M1b di 0x40004000 (ramdisk + DT milik TWRP).
2. `shim.c` (A32), jalur A (kata status di 0x43f10000 bukan 'J2P1'):
   log_init, tulis banner + r0/r1/r2 dari LK, garis magenta di framebuffer,
   pasang watchdog 20 detik (macet = reset warm, DRAM dipertahankan), set kata
   status 'J2P1', `smc` 0x82000200 -> 0x40008000. Bila SMC kembali: catat nilai
   r0, reset.
3. `hello64.c` (A64) bila SMC berhasil: catat CurrentEL, MPIDR_EL1, SCTLR_EL1,
   gambar 4 pita, tunggu, reset warm.
4. Setelah reset: LK memuat image yang sama; shim jalur B (status = 'J2P1'):
   hapus status lalu `bx` ke zImage TWRP di 0x40024000 dengan r0/r1/r2 dari LK.
5. TWRP boot; `/sys/fs/pstore/console-ramoops` memuat log dari langkah 2-3.

## Parameter (semuanya dari sumber, belum terbukti di HP)
- Zona console ramoops: **0x43fce000**, 0x10000 B, header 12 B
  (`'DBGC'=0x43474244`, start, size). Kernel ini punya DUA zona console
  (cprz lalu bprz) sebelum ftrace/pmsg: dump = 0xe0000 - 2*0x10000 - 0x1000 -
  0x1000 = 0xbe000 (190 record x 4 KiB) -> cprz = 0x43f10000 + 0xbe000.
  (Koreksi: perkiraan awal 0x43fde000 salah.) Diperkuat: console-ramoops hasil
  tes panic berukuran 65524 B = 0x10000 - 12.
- TOPRGU **0x10212000** (dari device tree HP: `soc/toprgu@10212000`,
  compatible mediatek,mt6735-rgu). Register: MODE 0x00 (key 0x22000000), LENGTH
  0x04 (=((detik*64)<<5)|8), RESTART 0x08 (0x1971), SWRST 0x14 (0x1209).
  DDR_RESERVE = bit 7 MODE.
  **Batas**: field timeout 11 bit => maksimum ~31 dtk (90 dtk terpotong jadi 26
  dtk; ditemukan di M2). Gunakan <=30 dtk dan `wdt_kick()` (tulis 0x1971 ke
  RESTART) untuk memperpanjang.
- Kata status 0x43f10000 = awal zona dump 0 ramoops (dipakai sendiri; Linux
  akan mengabaikan karena signature tidak cocok).
- Tumpukan: A32 0x40007f00, A64 0x40020000 (di padding blob).
- Layout blob: shim 0x0000, hello64 0x4000, zImage TWRP 0x20000 (selisih
  tetap terhadap 0x40004000).

## Verifikasi yang sudah dilakukan (observasi)
- Build bersih (-Wall -Wextra), tanpa simbol tak terdefinisi.
- Disassembly: konstanta, `smc 0`, `bx r3`, `mrs currentel/mpidr/sctlr`.
- Image dibandingkan dengan templat TWRP: ramdisk, DTBH, trailer, alamat
  identik; zImage TWRP identik byte demi byte di blob+0x20000.
- Uji host: format log yang dihasilkan lolos logika `persistent_ram_post_init`
  kernel (sig, start<=size<=kapasitas) dan terbaca utuh.
- Ukuran image 14.839.824 B < 16.777.216 B (partisi boot).

## Belum diketahui
- LK menerima kernel non-zImage ini; SMC berfungsi; DRAM bertahan melewati reset
  WDT-SW tanpa kernel Linux menyalakan DDR_RESERVE sebelumnya (kita set sendiri).
- Offset zona console benar (terbukti hanya bila log terbaca di pstore).
- Hasil yang mungkin dibaca dari pstore: (a) tidak ada log -> shim tak jalan atau
  reset tidak warm; (b) "shim A32 ran" saja -> SMC macet/WDT mereset; (c) plus
  "SMC returned r0=..." -> SMC ditolak; (d) plus "A64 ran" + CurrentEL ->
  AArch64 berhasil.

## Flash / pulang
Flash: `heimdall flash --boot phase4/m1b/out/boot_m1b.img --no-reboot`.
Pulang bila HP tidak kembali ke TWRP: Download mode (Vol Down+Home+Power, Vol Up),
flash `bahan/twrp/extracted/recovery.img` atau boot stok ke `boot`.
