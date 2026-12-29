#!/bin/bash
# Golden v6 = v5 (stage8) + layanan launchd yang dinonaktifkan. TIDAK menulis ke HP.
# Pakai: scripts/mkgolden_v6.sh [OUT.img]    (default ~/ipsw-j2-iphone6-1/root-v6j.img); J2_DISABLE="label ..." (default com.apple.fairplayd.H2)
# Sebab: fairplayd.H2 keluar sendiri (tanpa perangkat kerasnya) dan tak dijalankan ulang, tetapi port layanannya tetap terdaftar di launchd,
# jadi lockdownd (bringup_stuff_ok, MIG 1203) menunggu balasan selamanya dan SpringBoard (lockdown_copy_value) ikut tertahan.
# Label di /private/var/db/com.apple.xpc.launchd/disabled.plist tak dimuat launchd -> bootstrap_look_up gagal -> klien lanjut tanpa layanan itu.
set -euo pipefail
cd "$(dirname "$0")/.."
ST=$HOME/ipsw-j2-iphone6-1; OUT=${1:-$ST/root-v6j.img}; S=$ST/stage9
[ -e "$ST/stage8" ] || { echo "jalankan scripts/mkgolden_v5.sh dulu"; exit 1; }
[ -e "$S" ] || { rm -rf "$S.tmp"; cp -al "$ST/stage8" "$S.tmp"; mv "$S.tmp" "$S"; }
python3 -I - "$S/private/var/db/com.apple.xpc.launchd/disabled.plist" ${J2_DISABLE:-com.apple.fairplayd.H2} <<'PY'
import plistlib, sys, os
f = sys.argv[1]
if os.path.lexists(f): os.unlink(f)
plistlib.dump({k: True for k in sys.argv[2:]}, open(f, 'wb')); os.chmod(f, 0o644); print(open(f).read())
PY
python3 -I scripts/mkhfsx_j2.py "$OUT" "$S" --slack-mb "${J2_SLACK:-485.98828125}" --journal-mb 8 --mkdir dev --mkdir private/tmp
N=$(( $(stat -c %s "$OUT") / 512 )); echo "sektor: $N (harus = j2_emmc_len 7588920)"; [ "$N" -eq 7588920 ]
sha256sum "$OUT" | tee "$OUT.sha256"
