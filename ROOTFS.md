# Membangun image root untuk QEMU (iOS 12.5.8 / iPhone6,1)

Semua berkas Apple tetap LOKAL dan di luar git (aturan AGENTS.md). Izin unduhan dari user sudah ada untuk: IPSW iPhone6,1 12.5.8 dan 7-Zip 23.01.
Lokasi di mesin pengembang (bukan di repo): `~/ipsw-j2-iphone6-1/` dan `~/tools-7zz/`. Ruang disk host sempit (~8 GB bebas pada 2026-12-26): hati-hati.

## Bahan
- IPSW: `iPhone_4.0_64bit_12.5.8_16H88_Restore.ipsw` (3.017.069.797 B), SHA-256 `65bb7235c1c8c76c951a37c76746c3e7015fdbe9f05850e1a4705103c1f00238`
  (URL dari `api.ipsw.me/v4/device/iPhone6,1?type=ipsw`, CDN `updates.cdn-apple.com`).
- Root FS = `038-87199-058.dmg` (di dalam IPSW). Berisi partisi **APFS** (bukan HFS+). Kernel kita tak punya APFS, jadi berkas diekstrak di host lalu
  ditumpuk ke image HFSX.
- `7zz` 23.01 (`https://www.7-zip.org/a/7z2301-linux-x64.tar.xz`) membaca APFS; berkas terkompresi decmpfs diekstrak sebagai berkas kosong + `:com.apple.decmpfs` +
  `:com.apple.ResourceFork`.

## Langkah
1. `unzip IPSW 038-87199-058.dmg` ke folder `x/`.
2. `7zz x -y x/038-87199-058.dmg <jalur...>` ke folder `rootfs/`. Jalur yang kini dipakai: `sbin`, `usr/lib/dyld`, `usr/libexec`, `usr/bin`, `usr/sbin`,
   `System/Library/LaunchDaemons`, `System/Library/Caches/com.apple.dyld/dyld_shared_cache_arm64` (1,27 GB), `System/Library/Caches/com.apple.xpcd/xpcd_cache.dylib`.
3. Pulihkan isi: `python3 -I scripts/decmpfs_j2.py $(find ... -name '*:com.apple.decmpfs' | sed 's/:com.apple.decmpfs$//')` (tipe 4 = zlib di resource fork didukung; tipe lain dilaporkan GAGAL).
4. Susun `stage/` (hardlink berkas, buang `*:com.apple*`, simpan symlink) + symlink `var`,`etc`,`tmp` -> `private/...`.
4b. Buat `stage/private/etc/fstab` berisi satu baris: `/dev/vd0 / hfs rw 0 0` (butuh patch 2600 supaya `mount -uw /` tak EPERM; sebelum itu dipakai `rw,noauto`; juga butuh `Library/Filesystems/hfs.fs/Contents/Resources/mount_hfs -> /sbin/mount_hfs`) (tanpa fstab, `fsck -fy` gagal "Filesystem cannot be checked"; dengan passno 1 tetap gagal; tanpa `noauto`, `mount -vat nonfs` mencari `/Library/Filesystems/hfs.fs/.../mount_hfs` yang tak ada).
4c. Salin `private/etc` dari dmg ke `stage/private/etc` (passwd, master.passwd, group, hosts, services [decmpfs], protocols, ttys, asl, ppp, racoon; fstab tetap milik kita). TANPA ini `getpwnam` di xpcproxy gagal (ENOENT) dan SEMUA LaunchDaemon exit 78.
5. `python3 -I scripts/mkhfsx_j2.py OUT.img stage --mkdir dev --mkdir private/var --mkdir private/etc --mkdir private/tmp --slack-mb 64`
   (HFSX tanpa jurnal, ditulis dari TN1150; divalidasi dengan `7zz l` dan boot QEMU).
6. Jalankan: `python3 -I scripts/qemu-j2.py kernel-src/built/KERNEL.unstripped --vblk OUT.img --secs 240 --out /tmp/qemu-j2-X`
   (`--vblk` memakai `snapshot=on`: tulisan guest tidak mengubah berkas). Tambah `--cmdline "-v debug=0x14e cpus=1 serial=0 j2_systrace=1"` untuk jejak syscall
   (`j2_vblk=1 rd=vd0 gicd_off=0 gicc_off=0x10000` ditambahkan otomatis). Keluaran: `console.txt` (ramoops), `fb.png` (framebuffer 540x960), `regs.txt`, `qemu.log`.

## Isi image terakhir (`root-full2.img`, 1,4 GiB, 548 berkas)
launchd, dyld, shared cache, xpcd_cache.dylib, /sbin (fsck, mount, ...), /usr/libexec, /usr/bin, /usr/sbin, 319 plist LaunchDaemons. Belum ada: framework lain,
`/System/Library/*` selain cache & LaunchDaemons, `/Library`, `/private/var` berisi.

## Catatan
- Layar QEMU hanya menampilkan log kernel awal (video console berhenti setelah `mig_table_max_displ`); output sesudahnya hanya di ramoops (`console.txt`).
- Jangan commit apa pun dari `~/ipsw-j2-iphone6-1/`. `kernel-src/built/*` di-gitignore.


## Catatan penting: sumber layanan launchd
launchd membaca definisi LaunchDaemons dari `System/Library/Caches/com.apple.xpcd/xpcd_cache.dylib` (WAJIB ada, kalau tidak: panic 'No service cache'). Mengubah/menambah plist di `System/Library/LaunchDaemons` TIDAK mengubah layanan yang dimuat. Untuk mengubah layanan harus mengubah cache atau launchd.
