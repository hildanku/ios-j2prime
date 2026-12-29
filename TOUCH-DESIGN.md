# Rancangan sentuh (Zinitix BT541) di J2 Prime (SM-G532G)  — RISET, belum ada kode

Status 2026-12-29: masih riset, tetapi kini PRIORITAS: layar "Hello" sudah tampil di HP dan butuh tombol Home/sentuh. Label: [observasi] = terbaca dari perangkat/sumber, [dugaan] = belum terbukti.

## 1. Perangkat keras [observasi, sysfs kernel Android di TWRP, hanya baca]
- IC sentuh: Zinitix `bt541_ts` (`sec_touchscreen`), I2C3 (kontroler MT6737T `0x1100f000`), alamat `0x20`, interupsi `mt-eint 62`.
- PMIC/charger+fuel gauge `s2mu005` (i2c1 0x3d; i2c2 0x3b), LCD bias IC (i2c1 0x3e), grip tc305k (i2c23 0x20).
- Tombol: `mtk-kpd` (0x10003000) + `gpio_keys`.
- [dugaan] catu daya IC sentuh datang dari regulator PMIC (s2mu005) atau LDO MT6323/MT6350; di boot kita (loader, bukan Android) mungkin MATI. Cari di
  kernel Android: DT node `bt541_ts` (properti `vdd-supply`/`avdd`), atau `/sys/class/regulator`. Proyek `sweet` menemui hal sama: LDO harus di-vote (RPMh) sebelum IC menjawab.

## 2. Protokol BT541 (dari driver Linux mainline `drivers/input/touchscreen/zinitix.c`, GPL; ringkas)
Alamat register 16-bit, semua little-endian. Tulis perintah = kirim 2 byte `[reg_lo,reg_hi]`; tulis u16 = 4 byte `[reg, val]`.
Baca = DUA transaksi terpisah (kirim alamat 2 byte, lalu baca N byte); satu transaksi gabungan (repeated start) TIDAK jalan.
Urutan nyala: catu on, tunggu 15 ms; `0xC000<-1` (10 us); perintah `0xC004` (10 us); `0xC002<-1` (2 ms); `0xC001<-1` (tunggu 40 ms).
Init: perintah `0x0000` (SWRESET); baca `0x0011..0x0013` (rev chip, fw, data); `0x00F0<-0` (matikan int); `0x00C0<-Xmax`, `0x00C1<-Ymax`;
`0x0015<-5` (jari); `0x00B0<-0` (tombol); `0x0019<-2`, `0x0010<-2` (mode titik); `0x00F0<-0x000F` (int: PT_CNT_CHANGE|DOWN|MOVE|UP);
10x perintah `0x0003` (bersihkan antrean, jeda 10 us); aktifkan IRQ.
Tiap interupsi: baca 44 byte dari `0x0080`: `u16 status; u8 finger_mask; u8 timestamp; point[5] {u16 x; u16 y; u8 width; u8 sub_status; u8 minor; u8 angle}`;
titik valid bila bit `finger_mask` i set dan `sub_status & 1` (EXIST); `&2` DOWN, `&4` MOVE, `&8` UP. LALU tulis perintah `0x0003` (ack) di semua jalur.
Samsung memakai firmware BT541 sendiri (`bt541_ts`); registernya kemungkinan sama [dugaan], cek dgn membaca `0x0011` (rev) saat bring-up.

## 3. Yang harus dibangun (urutan)
1. Driver I2C master MTK (I2C3 @0x1100f000; PIO, tanpa DMA): atur clock/divider, alamat slave, FIFO tulis/baca, status. Referensi: driver Linux `i2c-mt65xx.c`.
   Pin SDA/SCL (pinmux) mungkin sudah diatur loader/bootloader Samsung [dugaan]; cek.
2. Catu daya IC (lihat bag. 1) dan pin reset/IRQ (GPIO, EINT62).
3. Driver kernel `j2_touch.c`: nyalakan IC, tunggu EINT62 (atau polling 60 Hz dulu: lebih sederhana, tanpa EINT), baca titik, kirim ke lapis HID.
4. Lapis HID iOS 12: backboardd mencari `AppleMultitouchSPI`/`AppleMultitouchDevice` dan layanan IOHIDEventService [observasi iotrace]. Proyek `sweet` memakai IOHIDFamily
   (IOHIDEventServiceUserClient, IOHIDEventServiceQueue, IOHIDEvent) apa adanya + `IOHIDEventService` minimal dgn properti `HIDServiceSupport=true`, `DeviceUsagePairs`
   (digitizer), dan fungsi `hid_touch(finger, down, x, y)`. Untuk iOS 12 versi IOHIDFamily/ABI berbeda: bongkar `IOHIDLib`/`IOHIDFamily` di dyld cache iOS 12 dulu.
   Arah lain (eshard iOS 14): backboardd menolak input non-digitizer; butuh layanan `AppleMultitouchDevice`.
5. Tombol: Power/Volume/Home lewat `mtk-kpd` + `gpio_keys` -> `consumer page` HID.
Perkiraan: besar (beberapa sesi); I2C+catu daya adalah risiko terbesar (tak bisa diuji di QEMU).
