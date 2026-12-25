# M3 - loader tahap-2 dengan driver eMMC (rencana + langkah 1)

Tujuan M3: dari kode AArch64 kita sendiri, baca eMMC (MSDC0) supaya kernel XNU,
ADT, dan root bisa dimuat dari penyimpanan (partisi `boot` hanya 16 MiB).

## Pendekatan (observasi dari source)
- Referensi: `drivers/mmc/host/mediatek/mt6735/mt_dump.c` kernel G532G = driver
  eMMC polling minimal (`simp_msdc_cmd`, `simp_msdc_pio_read/write`) untuk crash dump.
- MSDC0 di `0x11230000` (device tree `mtk-msdc.0/msdc0@11230000`; clock DT
  mmc-hs400-1_8v, bus 8-bit). Offset: CFG 0x00, IOCON 0x04, PS 0x08, INT 0x0c,
  FIFOCS 0x14, RXDATA 0x1c, SDC_CFG 0x30, SDC_CMD 0x34, SDC_ARG 0x38, SDC_STS 0x3c,
  SDC_RESP0 0x40, SDC_BLK_NUM 0x50.
- Kita MENUMPANG pada keadaan controller+kartu dari LK (tidak init ulang clock/pin).
  CMD17_RAW = 17 | 1<<7 | 1<<11 | 512<<16 = 0x2000891; CMD13_RAW = 0x8d (RCA=1).

## Langkah 1 (dibangun, belum dijalankan): uji baca
`phase4/m3/m3_main.c` + `phase4/m3/emmc.h`: log MSDC_CFG/IOCON/PS/SDC_CFG/STS,
CMD13 (status kartu), baca LBA 0..15, hash FNV per sektor. Bandingkan dengan
`phase4/m3/expected_lba0_15.txt` (dari `backups/.../mmcblk0_first1MiB.bin` memakai
`scripts/expected_fnv.py`). Layar: konsol di 0x7fafe000 (hasil M2).
Hanya BACA dari kartu; satu-satunya tulis ke controller: bit PIO di MSDC_CFG.

## Langkah berikutnya (urut)
2. Baca banyak sektor (CMD18 atau loop CMD17), cek kecepatan; baca partisi
   `userdata`/cadangan dan bandingkan dengan dump.
3. Pilih lokasi image XNU/ADT/ramdisk di eMMC (keputusan user; Android tidak
   dihapus tanpa persetujuan); format loader sederhana (header + offset).
4. Loader memuat ke RAM, turun dari EL2 ke EL1, lompat ke kernel (M4/M5).
Tulis ke eMMC (selain `boot` yang sudah kita pakai) HANYA dengan izin eksplisit.

## Risiko
- Jika LK meninggalkan controller di mode DMA/HS400 dengan tuning yang tidak cocok
  untuk PIO, baca bisa gagal (CRC/timeout); log akan menunjukkan kodenya.
- Register yang salah/clock gated -> bus macet -> WDT 20 dtk mereset ke TWRP.
