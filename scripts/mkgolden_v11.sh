#!/bin/bash
# Golden v11 = v10 (stage12, ForceNoBuddy) + identityservicesd dinonaktifkan. TIDAK menulis ke HP.
# Pakai: scripts/mkgolden_v11.sh [OUT.img]    (default ~/ipsw-j2-iphone6-1/root-v11j.img); J2_SLACK=MiB
# Sebab: ~150 stackshot "X timed out connecting to identityservicesd" (uji #22/#23): layanan itu hidup tetapi tak menjawab, 17 layanan
# menunggunya. [dugaan] bila dinonaktifkan klien gagal cepat (seperti fairplayd/CommCenter). iMessage/FaceTime memang tak bisa jalan.
set -euo pipefail
cd "$(dirname "$0")/.."
ST=$HOME/ipsw-j2-iphone6-1; OUT=${1:-$ST/root-v11j.img}; S=$ST/stage13; SEKTOR=7588920
[ -e "$ST/stage12" ] || { echo "butuh stage12 (mkgolden_v10.sh)"; exit 1; }
[ -e "$S" ] || { rm -rf "$S.tmp"; cp -al "$ST/stage12" "$S.tmp"; mv "$S.tmp" "$S"; }
python3 -I - "$S/private/var/db/com.apple.xpc.launchd/disabled.plist" com.apple.fairplayd.H2 com.apple.CommCenter com.apple.bluetoothd com.apple.identityservicesd <<'PY'
import plistlib, sys, os
f = sys.argv[1]
if os.path.lexists(f): os.unlink(f)      # lepas dari hardlink stage12
plistlib.dump({k: True for k in sys.argv[2:]}, open(f, 'wb')); os.chmod(f, 0o644); print(sorted(plistlib.load(open(f, 'rb'))))
PY
python3 -I scripts/mkhfsx_j2.py "$OUT" "$S" --slack-mb "${J2_SLACK:-450.375}" --journal-mb 8 --mkdir dev --mkdir private/tmp
N=$(( $(stat -c %s "$OUT") / 512 )); echo "sektor: $N (harus = j2_emmc_len $SEKTOR)"
[ "$N" -eq "$SEKTOR" ] || { echo "ulangi dgn J2_SLACK=$(python3 -c "print(${J2_SLACK:-450.375}+($SEKTOR-$N)/2048)")"; exit 1; }
sha256sum "$OUT" | tee "$OUT.sha256"
