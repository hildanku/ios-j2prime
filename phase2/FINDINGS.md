# Fase 2 - temuan awal (diambil dari TWRP, root, hanya baca)

Sumber mentah: `phase2/from-twrp/` (di-.gitignore: berisi serial/dmesg).
Semua butir di bawah adalah **observasi** kecuali ditandai **[dugaan]**.
Catatan: kernel yang berjalan adalah kernel TWRP
(`Linux 3.18.53-Madness+ (almond@porky) 2021`), bukan kernel stok Samsung
3.18.19. Peta perangkat keras seharusnya sama, tapi dmesg-nya bukan dmesg stok.

## Kernel cmdline (disunting: serial, cordon, connie dihapus)
```
console=tty0 console=/dev/null,115200n1 printk.disable_uart=1 root=/dev/ram
vmalloc=496M androidboot.sec_atd.tty=/dev/ttyMT0 androidboot.hardware=mt6735
lcm=1-s6d78a0x02_dsi_qhd_vdo fps=5971 vram=7340032 lcd_id=ID286108
bootprof.pl_t=937 bootprof.lk_t=4327 sec_debug=0 sec_watchdog.sec_pet=5
fg_reset=1 androidboot.debug_level=0x4f4c androidboot.hw_rev=5 pmic_info=83
androidboot.serialno=<redacted> androidboot.odin_download=1
androidboot.bootloader=G532GDXS1ARF3 sec_debug.reset_reason=9 cordon=<redacted>
connie=<redacted> androidboot.warranty_bit=1 androidboot.selinux=enforcing
sec_tima_log=0x200000@0x43b00000 androidboot.security_mode=<angka>
```
- Konsol UART dimatikan oleh bootloader: `printk.disable_uart=1`,
  `console=/dev/null`. UART0 dipakai pabrik (`sec_atd.tty=/dev/ttyMT0`).
- `androidboot.warranty_bit=1` sekarang (di Android sebelum flash: `0`).
  Flash recovery/boot kustom menyalakan warranty bit.
- Layar: panel `s6d78a0x02` DSI QHD (540x960) video mode, `vram=7340032`.

## Peta memori (/proc/iomem)
- RAM mulai `0x40000000`, terpecah karena area reserved; akhir `0x9f5bffff`
  (total ~1,37 GiB):
  `40000000-42ffffff`, `43030000-77ffffff`, `7cd00000-7dffffff`,
  `7e030000-7f7fffff`, `80000000-9f5bffff`.
- Kernel code Linux di `0x40004000`. Area `sec_tima_log` di `0x43b00000`.
- Periferal terlihat: i2c `0x11007000/11008000/11009000/1100f000`, spi
  `0x1100a000`, Mali `0x13040000`, msdc1 `0x11240000`.
- UART MediaTek (apuart): UART0 `0x11002000` (irq 123), UART1 `0x11003000`,
  UART2 `0x11004000`, UART3 `0x11005000`, UART4 `0x1100d000`; base_baud 1625000.
- Interrupt controller di device tree: `interrupt-controller@10220000`.
- eMMC: `mmc0` HS400, kartu `QN16BB`, 7,28 GiB; boot0/boot1/rpmb masing-masing
  4 MiB.

## Jalur log tanpa solder
- `/proc/last_kmsg` ada. **[dugaan]** Kernel kita sendiri yang panic bisa
  dibaca dari TWRP pada boot berikutnya (perlu diuji; tergantung ram console
  yang dipakai kernel kita).
- Dmesg stok tersedia (`dmesg.txt`).
- Log `muic_init_gpio_cb: usb_path(PDA), uart_path(AP)` menunjukkan ada chip
  MUIC Samsung yang bisa mengarahkan UART lewat konektor micro-USB.
  **[dugaan, belum diverifikasi]** Pada banyak Samsung, kabel/resistor JIG di
  pin ID micro-USB mengaktifkan UART tanpa membongkar HP. Perlu dicek untuk
  model ini sebelum membeli atau membuat apa pun.

## Device tree hidup
- `phase2/from-twrp/device-tree/` (3719 berkas, 17 MB). Root model:
  "Samsung GrandPrimePlus LTE CIS rev04 board based on MT6737T",
  compatible `samsung, GrandPrimePlus LTE CIS SER 04`, `mediatek,MT6735`.

## MUIC (UART lewat micro-USB) - hasil cek (hanya baca)
Observasi:
- Chip MUIC = **Samsung S2MU005** (driver `muic-s2mu005`; `sm5504` hanya
  ikut diinisialisasi). Revisi: vendor=0x5, ver=0x3, dev_id=0x13. Terdaftar
  di sysfs sebagai `/sys/bus/platform/devices/s2mu005-muic`.
- Log kernel: `muic_init_gpio_cb: usb_path(PDA), uart_path(AP), rustproof(T)`,
  `rustproof is enabled`. Ada interupsi attach/detach/vbus/adc_change.
- Saat dicolok ke PC: `adc: 1f`, `attached_dev: USB`,
  `usb_state: USB_STATE_CONFIGURED`.
- sysfs `/sys/class/sec/switch/`: `adc`, `attached_dev`, `uart_en` (nilai 0),
  `usb_en`, `usb_state`, `otg_test`, `apo_factory`. Tidak ada yang ditulis.
- Jalur UART utama kernel: `ttyMT0` (UART0 `0x11002000`).

Dugaan (BELUM diverifikasi untuk HP ini):
- Pada driver MUIC Samsung umum, resistor ID tertentu di pin ID micro-USB
  (kabel JIG: ~523 kOhm "UART OFF", ~619 kOhm "UART ON") membuat MUIC mengarahkan
  D+/D- ke UART AP. Nilai ADC kode driver dan polaritas TX/RX harus dicek di
  kernel source Samsung SM-G532G (opensource.samsung.com), driver
  `s2mu005-muic`, sebelum membuat kabel.
- Level tegangan UART belum diketahui (bisa 1,8 V). Jangan sambung USB-UART
  3,3 V sebelum diukur/dipastikan.
- `rustproof` aktif bisa mengubah perilaku saat ada kelembapan/ID aneh.

## MUIC - hasil baca kernel source (konfirmasi dugaan di atas)
Sumber: repo komunitas `SubZero7748/android_kernel_samsung_grandppltedx`
(kernel G532G untuk LineageOS 14.1, 153 MB, commit terakhir 2019-01-04;
BUKAN rilis resmi Samsung, bisa sedikit beda dari stok ARF3). Berkas yang
dibaca lewat `gh api`, tanpa mengunduh repo: `drivers/muic/s2mu005-muic.c`,
`include/linux/muic/muic.h`, `include/linux/muic/s2mu005-muic.h`.
Observasi dari source:
- Tabel ADC (pin ID ke GND): `ADC_JIG_UART_OFF = 0x1c` (523 kOhm),
  `ADC_JIG_UART_ON = 0x1d` (619 kOhm), `ADC_UART_CABLE = 0x16` (150 kOhm),
  `ADC_OPEN = 0x1f`. Kabel USB biasa = 0x1f seperti yang terbaca di HP.
- JIG_UART_OFF / JIG_UART_OFF_VB -> `attach_jig_uart_boot_off` ->
  `switch_to_uart` -> `com_to_uart` -> register manual switch `MANSW_UART`
  (DM=2, DP=2): D-/D+ diarahkan ke UART AP (`uart_path(AP)` di HP ini).
- **Rustproof memblokir UART:** bila `is_rustproof` benar, `com_to_uart` hanya
  membuka (open) switch dan TIDAK mengarahkan ke UART. HP ini rustproof aktif
  (`uart_en` = 0). sysfs `uart_en` (mode 0664) menulis `is_rustproof`:
  `1` = UART diizinkan, `0` = diblokir. Bersifat runtime (hilang saat reboot).
- Register: `S2MU005_REG_MUIC_SW_CTRL` (bit DM[7:5], DP[4:2], JIG[0]).
Belum diketahui / harus diuji:
- Pin mana TX dan mana RX di D+/D- (driver tidak menyebut).
- Level tegangan UART (kemungkinan 1,8 V; harus diukur atau dikunci dengan
  level shifter).
- Kernel iOS/XNU kita nanti harus memprogram MUIC lewat I2C sendiri (tidak ada
  Linux yang mengarahkan switch); jalur ini hanya jalan kalau bootloader/MUIC
  sudah dalam keadaan UART saat kernel kita mulai. Belum diuji.
Perkiraan perangkat keras (belum dibeli, belum diuji): breakout micro-USB,
resistor ~523 kOhm (mis. 470k + 56k seri) antara pin ID dan GND, USB-UART
dengan level 1,8 V atau level shifter, multimeter.

## Log tanpa UART: ram console / ramoops (last_kmsg)
Observasi (kernel TWRP, root, hanya baca):
- `/proc/last_kmsg` ada tapi isinya hanya header ("ram console header,
  hw_status: 0, fiq step 0") karena boot sebelumnya normal.
- Memori yang dicadangkan (alamat fisik tetap):
  - `0x43000000-0x4302ffff` ATF reserved (jangan disentuh); juga ATF
    `0x9f5c0000-0x9fffffff`.
  - `0x43f00000-0x43f0ffff` (64 KiB) MediaTek ram_console.
  - `0x43f10000`, ukuran `0xe0000` (896 KiB): ramoops/pstore (ecc=0,
    console_size 0x10000, pmsg_size 0x1000, ftrace_size 0x1000,
    record_size 0x1000, dump_oops=1).
  - `0x43ff0000` minirdump (MediaTek).
  - `0x7f800000-0x7f8fffff` consys (Wi-Fi/BT).
- TWRP kernel tidak punya `/dev/mem`, jadi RAM mentah tidak bisa dibaca dari
  userspace. `/sys/fs/pstore` kosong sekarang. Satu-satunya jalur baca:
  pstore (berkas di `/sys/fs/pstore` setelah boot Linux berikutnya).
- `kernel.panic=1` (reboot 1 detik setelah panic), `panic_on_oops=1`,
  sysrq=1.
Dugaan / belum diuji:
- DRAM bertahan melewati reset (watchdog/panic) dan preloader/LK tidak
  menghapus area itu. Harus diuji dulu dengan panic terkendali di TWRP
  (`echo c > /proc/sysrq-trigger`), lalu cek `/sys/fs/pstore`.
- Kernel iOS/XNU kita bisa menulis teks ke area ramoops dengan format
  persistent_ram (signature 'DBGC', start, size, data; ecc 0) supaya muncul
  sebagai `console-ramoops` di pstore. Offset zona console harus dihitung dari
  source ramoops kernel 3.18 (jumlah zona dump, ftrace per CPU atau tunggal);
  belum diverifikasi.

## HASIL TES: DRAM bertahan melewati panic + reset (last_kmsg/pstore bekerja)
Tes terkendali di TWRP: `sync; echo c > /proc/sysrq-trigger` (14:08 lokal).
Observasi:
- HP reset sendiri dan kembali ke TWRP (`adb` state `recovery`) dalam ~18 s,
  tanpa tombol.
- `/sys/fs/pstore` sekarang berisi `console-ramoops` (65524 byte),
  `dmesg-ramoops-0.enc.z` (2297), `dmesg-ramoops-1.enc.z` (2317).
  `/proc/last_kmsg` 65570 byte, header `hw_status: 2` (reset watchdog).
- `console-ramoops` memuat log boot sebelumnya sampai "SysRq : Trigger a crash",
  backtrace, "Kernel panic - not syncing: Fatal exception" (uptime ~975 s).
- Kesimpulan: isi DRAM di area ramoops bertahan melewati reset warm, dan
  preloader/LK tidak menghapusnya. Syarat utama jalur "log tanpa UART" TERPENUHI
  untuk kernel Linux. Untuk kernel iOS/XNU: belum diuji (butuh kernel yang
  menulis format persistent_ram ke 0x43f10000 + offset zona console).
- Salinan mentah: `phase2/from-twrp/pstore-after-panic/` (di-.gitignore).
