# Log J2 Prime

Format: tanggal - fase - perintah/aksi - hasil. Tandai **[observasi]** atau
**[dugaan]**.

## 2026-12-25
- Folder dan rencana dibuat.
- Fase 0, perintah adb baca-saja dijalankan (perangkat terdeteksi via adb).
  **[observasi]**
  - Model `SM-G532G`, device `grandpplte` (Galaxy Grand Prime Plus / J2 Prime),
    bootloader `G532GDXS1ARF3`, Android 6.0.1 (SDK 23), patch 2018-06-01.
  - SoC `MT6737T` (ro.hardware mt6735). Board string: "Samsung GrandPrimePlus
    LTE CIS rev04 board based on MT6737T".
  - CPU: 4x Cortex-A53 (part 0xd03), tetapi kernel Android **32-bit**:
    `Linux 3.18.19 armv7l`, `CPU architecture: 7`, abilist armeabi-v7a,armeabi.
  - RAM: MemTotal 1440820 kB (~1,37 GiB). Bebas hanya ~350 MB saat Android jalan.
  - Penyimpanan: eMMC `mmcblk0` 7634944 kB (~7,3 GiB), 29 partisi; userdata =
    mmcblk0p29 (~3,6 GiB), system = p26 (~3 GiB).
  - Partisi bernama (by-name): BOTA0-2, EFS, PARAM, PERSISTENT, RESERVE2,
    STEADY, boot, cache, efuse, hidden, keystore, **lk**, md1dsp, md1img,
    nvdata, nvram, omekeystore, para, proinfo, protect1, protect2, recovery,
    **seccfg**, secro, system, tee1, userdata. (Bootloader MediaTek = LK;
    status kunci biasanya di seccfg.)
  - `sys.oem_unlock_allowed = 0`; `ro.boot.warranty_bit = 0`.
    `ro.boot.flash.locked` dan `verifiedbootstate` kosong.
  - `/proc/cmdline` tidak bisa dibaca tanpa root (Permission denied).
  - Toggle "OEM unlocking" ada di Developer options, tetapi posisinya MATI
    (laporan user). Belum diketahui apakah bisa dinyalakan.
- **[dugaan]** Dengan kernel 32-bit dan RAM ~1,4 GiB, target iOS 9/10 armv7
  tetap yang paling masuk akal; perlu diuji apakah kernel kita bisa jalan di
  AArch32 sejak boot atau harus beralih ke AArch64 dari LK.
- Toggle "OEM unlocking" dinyalakan user; `sys.oem_unlock_allowed` = 1
  **[observasi]**. Bootloader BELUM di-unlock (toggle hanya mengizinkan).
- Belum dilakukan (toggle sudah, sisanya belum): coba nyalakan toggle OEM unlocking; kernel source Samsung
  (opensource.samsung.com untuk SM-G532G); cek mtkclient/BROM; UART.
