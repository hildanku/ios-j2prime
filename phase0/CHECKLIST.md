# Fase 0 - Checklist identifikasi (hanya baca, tidak mengubah apa pun)

Persiapan di HP: Settings -> About -> ketuk Build number 7x -> Developer
options -> aktifkan USB debugging. Sambungkan USB, setujui prompt di HP.

## A. Fisik (tanpa perintah)
- [ ] Nomor model di label belakang baterai / Settings -> About: ________
- [ ] Foto label (jangan commit; ada IMEI/serial)
- [ ] Toggle "OEM unlocking" ada di Developer options? ya / tidak / abu-abu
- [ ] Status "FRP lock" / akun Google terpasang? ya / tidak

## B. Perintah adb (observasi; salin hasil ringkas ke ../LOG.md)
```bash
adb devices
adb shell getprop ro.product.model
adb shell getprop ro.product.device
adb shell getprop ro.build.version.release
adb shell getprop ro.build.version.sdk
adb shell getprop ro.bootloader
adb shell getprop ro.boot.flash.locked
adb shell getprop ro.boot.verifiedbootstate
adb shell getprop ro.hardware
adb shell getprop ro.board.platform
adb shell getprop ro.product.cpu.abilist
adb shell cat /proc/cpuinfo
adb shell cat /proc/meminfo | head -3
adb shell cat /proc/partitions
adb shell ls -l /dev/block/platform/*/by-name
adb shell cat /proc/cmdline
adb shell uname -a
adb shell getprop | grep -i -E "mtk|mt67|oem|unlock"
```
JANGAN menyalin IMEI, serial (`ro.serialno`), atau MAC ke LOG.md / git.

## C. Yang perlu dijawab dari hasil di atas
| Pertanyaan | Jawaban | Sumber (perintah) |
| --- | --- | --- |
| Model & varian persis | | |
| SoC (MT6737T?) | | |
| RAM nyata | | |
| Penyimpanan & daftar partisi | | |
| Android & level patch | | |
| Bootloader terkunci? | | |
| OEM unlock tersedia? | | |
| Kernel cmdline (UART console?) | | |

## D. Setelah selesai
- [ ] Tulis ringkasan di ../LOG.md
- [ ] Unduh kernel source Samsung untuk model persis dari opensource.samsung.com
      (simpan di luar git; catat nama file dan sha256)
- [ ] Putuskan: lanjut ke Fase 1 atau berhenti / ganti perangkat
