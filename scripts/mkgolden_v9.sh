#!/bin/bash
# Golden v9 = v8 (stage10) + com.apple.purplebuddy.plist yg menandai Setup SUDAH SELESAI. TIDAK menulis ke HP.
# Pakai: scripts/mkgolden_v9.sh [OUT.img]    (default ~/ipsw-j2-iphone6-1/root-v9j.img); J2_SLACK=MiB
# Sebab: Applications/Setup.app tak ada di image, jadi layar "Hello" tak bisa dilewati. [dugaan] preferensi ini cukup.
set -euo pipefail
cd "$(dirname "$0")/.."
ST=$HOME/ipsw-j2-iphone6-1; OUT=${1:-$ST/root-v9j.img}; S=$ST/stage11; SEKTOR=7588920
[ -e "$ST/stage10" ] || { echo "butuh stage10 (mkgolden_v8.sh)"; exit 1; }
[ -e "$S" ] || { rm -rf "$S.tmp"; cp -al "$ST/stage10" "$S.tmp"; mv "$S.tmp" "$S"; }
python3 -I - "$S/private/var/mobile/Library/Preferences/com.apple.purplebuddy.plist" <<'PY'
import plistlib, sys, os
f = sys.argv[1]
if os.path.lexists(f): os.unlink(f)          # lepas hardlink ke stage10
plistlib.dump({'SetupDone': True, 'SetupFinishedAllSteps': True, 'SetupVersion': 11,
               'SetupState': 'SetupUsingAssistant', 'UserChoseLanguage': True}, open(f, 'wb'), fmt=plistlib.FMT_BINARY)
os.chmod(f, 0o600); print(plistlib.load(open(f, 'rb')))
PY
python3 -I scripts/mkhfsx_j2.py "$OUT" "$S" --slack-mb "${J2_SLACK:-450.3828125}" --journal-mb 8 --mkdir dev --mkdir private/tmp
N=$(( $(stat -c %s "$OUT") / 512 )); echo "sektor: $N (harus = j2_emmc_len $SEKTOR)"
[ "$N" -eq "$SEKTOR" ] || { echo "ulangi dgn J2_SLACK=$(python3 -c "print(${J2_SLACK:-450.3828125}+($SEKTOR-$N)/2048)")"; exit 1; }
sha256sum "$OUT" | tee "$OUT.sha256"
