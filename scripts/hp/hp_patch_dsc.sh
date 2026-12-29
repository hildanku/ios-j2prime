#!/bin/bash
# Dari TWRP: tambal QuartzCore (tanpa GPU) langsung di userdata p29, HANYA dua blok 4 KiB (kode + hash halamannya); lihat scripts/patch_dsc_nogpu.py.
# Offset khusus golden v12 (dicetak patch_dsc_nogpu.py). Pakai: hp_patch_dsc.sh            -> hanya periksa (baca)
#        J2_CONFIRM_USERDATA=ya hp_patch_dsc.sh   -> tulis; WAJIB izin user eksplisit. Blok asli disimpan di ~/hp-logs/dsc-asli/.
set -eu
DEV=/dev/block/mmcblk0p29; C=$((0x161b3000 / 4096)); H=$((0x5c510000 / 4096))
W=~/hp-logs/dsc-asli; mkdir -p "$W"
[ "$(adb get-state)" = recovery ] || { echo "HP bukan di TWRP"; exit 1; }
[ "$(adb shell readlink /dev/block/platform/mtk-msdc.0/11230000.msdc0/by-name/userdata | tr -d '\r')" = $DEV ] || { echo "userdata BUKAN p29"; exit 1; }
[ "$(adb shell 'mount | grep -c mmcblk0p29' | tr -d '\r')" = 0 ] || { echo "p29 sedang di-mount"; exit 1; }
rd() { adb exec-out "dd if=$DEV bs=4096 skip=$1 count=1 2>/dev/null" > "$2"; [ "$(stat -c %s "$2")" = 4096 ]; }
T=$(mktemp -d); rd $C "$T/c"; rd $H "$T/h"
python3 -I - "$T" <<'PY'
import hashlib, sys
t = sys.argv[1]; c = bytearray(open(t + '/c', 'rb').read()); h = bytearray(open(t + '/h', 'rb').read())
assert c[0x640:0x64c].hex() == 'f30300aa0f000094000040f9', 'kode tak cocok (sudah ditambal / image lain?)'
assert h[0xfdf:0xfff] == hashlib.sha256(c).digest(), 'hash halaman tak cocok'
c[0x648:0x64c] = bytes.fromhex('05000014'); h[0xfdf:0xfff] = hashlib.sha256(c).digest()
open(t + '/c2', 'wb').write(c); open(t + '/h2', 'wb').write(h)
PY
echo "PERIKSA OK: blok $C dan $H cocok dgn yang diharapkan"
sha256sum "$T/c2" "$T/h2" | cut -c1-64
[ "${J2_CONFIRM_USERDATA:-}" = ya ] || { echo "hanya periksa; tidak menulis"; exit 0; }
cp "$T/c" "$W/blok-$C.bin"; cp "$T/h" "$W/blok-$H.bin"
adb push "$T/c2" /tmp/j2_c2 >/dev/null; adb push "$T/h2" /tmp/j2_h2 >/dev/null
adb shell "dd if=/tmp/j2_c2 of=$DEV bs=4096 seek=$C count=1 conv=notrunc,fsync 2>/dev/null; dd if=/tmp/j2_h2 of=$DEV bs=4096 seek=$H count=1 conv=notrunc,fsync 2>/dev/null; sync; echo 3 > /proc/sys/vm/drop_caches"
rd $C "$T/c3"; rd $H "$T/h3"
cmp "$T/c2" "$T/c3" && cmp "$T/h2" "$T/h3" && echo "SELESAI: baca-balik kedua blok COCOK"
