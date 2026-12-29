# ios-j2prime

iOS 12.5.8 berjalan di Samsung Galaxy J2 Prime (SM-G532G, MediaTek MT6737T) dengan kernel XNU 4903 yang dibangun sendiri. Proyek riset/hobi.

**Status (2026-12-29): layar "Hello" (Setup) iOS 12.5.8 tampil di HP asli.** Belum ada sentuhan/tombol, jadi belum bisa dipakai.

| Bagian | Status di HP asli |
|---|---|
| Kernel, interupsi, timer | jalan (1 core) |
| eMMC, HFS+ berjurnal | baca + tulis |
| launchd + layanan iOS | jalan, termasuk hidup ulang layanan |
| Layar (render CPU) | jalan, 540x960 |
| SpringBoard | sampai layar "Hello" |
| Sentuh, tombol | belum ada driver |
| Baterai, suara, Wi-Fi, Bluetooth, modem, kamera, GPU | belum ada |

## Mulai dari mana
- `CONTEXT-EXPORT.md`: keadaan terkini, aturan kerja, langkah berikut (baca ini dulu)
- `HANDOFF.md`: ringkasan + sejarah per sesi
- `LOG.md`: kronologi semua uji
- `ci/xnu4903/PATCHES.md`: daftar patch kernel
- `DISPLAY-DESIGN.md`, `TOUCH-DESIGN.md`: rancangan layar dan sentuh

Repo ini tidak memuat berkas Apple (IPSW, image root), firmware Samsung, atau dump perangkat. Semuanya harus disediakan sendiri.
