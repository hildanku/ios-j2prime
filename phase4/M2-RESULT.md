# M2 - HASIL: konsol layar berfungsi; geometri scanout dipetakan (2026-12-25)

## Foto layar (user) - observasi
Teks, bingkai, penggaris, batang warna tampil; nilai register benar. Format
piksel ARGB8888 little-endian (dword 0xffff0000 = merah, 0xff0000ff = biru).
Konten bergeser dan terbungkus (awal baris di tepi kanan).

## Dump register OVL0 (dibaca A64 dari konfigurasi LK) - observasi
EN=1, ROI=0x03c0021c (540x960), DATAPATH_CON=0x60000001, SRC_CON=0x9.
| Layer | CON | SRC_SIZE | PITCH | ADDR |
| --- | --- | --- | --- | --- |
| 0 | 0x000021ff | 540x960 | 0x00ff0880 (2176 B = 544 px; 0xff = alpha) | 0x7f900000 |
| 1, 2 | 0xff (mati) | 0 | 0 | 0 |
| 3 | 0x000021ff | 540x960 | 0x00ff0870 (2160 B = 540 px) | **0x7fafe000** |
RDMA0: GLOBAL=0x101, SIZE0=0x21c, SIZE1=0x3c0, MEM_CON/PITCH/START=0 (direct link).
`0x7fafe000 - 0x7f900000 = 0x1fe000 = 544*960*4`.

## Kesimpulan
- Yang tampak = layer 3 (di atas layer 0), buffer 0x7fafe000, pitch 540 px.
- Penjelasan geseran di foto: buffer ke-2 yang saya isi berada di 0x7fafa400,
  3840 px (7 baris + 60 px) sebelum buffer layer 3 -> konten bergeser ~60 px dan
  terbungkus. Cocok dengan foto.
- Untuk konsol: tulis ke 0x7fafe000, pitch 540 px (diterapkan di
  `phase4/m2/console.h`, default FB0=0x7fafe000, NBUF=1). Belum diverifikasi
  ulang secara visual (akan terlihat di gambar M3 pertama).
- Alat: `./scripts/build_m2.sh regdump` (baca register) dan `m2_main` (konsol).
