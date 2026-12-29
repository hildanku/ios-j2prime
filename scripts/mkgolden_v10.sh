#!/bin/bash
# Golden v10 = v9 (stage11) + ForceNoBuddy di com.apple.purplebuddy.plist. TIDAK menulis ke HP.
# Pakai: scripts/mkgolden_v10.sh [OUT.img]    (default ~/ipsw-j2-iphone6-1/root-v10j.img); J2_SLACK=MiB
# Sebab: _Internal_BYSetupAssistantNeedsToRun (iOS 12) mengecek ForceNoBuddy paling awal -> NO, melewati semua alasan lain (ManagedConfiguration, mini buddy).
set -euo pipefail
cd "$(dirname "$0")/.."
ST=$HOME/ipsw-j2-iphone6-1; OUT=${1:-$ST/root-v10j.img}; S=$ST/stage12; SEKTOR=7588920
[ -e "$ST/stage11" ] || { echo "butuh stage11 (mkgolden_v9.sh)"; exit 1; }
[ -e "$S" ] || { rm -rf "$S.tmp"; cp -al "$ST/stage11" "$S.tmp"; mv "$S.tmp" "$S"; }
python3 -I - "$S/private/var/mobile/Library/Preferences/com.apple.purplebuddy.plist" <<'PY'
import plistlib, sys, os
f = sys.argv[1]
if os.path.lexists(f): os.unlink(f)          # lepas hardlink ke stage11
plistlib.dump({'ForceNoBuddy': True, 'SetupDone': True, 'SetupFinishedAllSteps': True, 'SetupVersion': 11,
               'SetupState': 'SetupUsingAssistant', 'UserChoseLanguage': True}, open(f, 'wb'), fmt=plistlib.FMT_BINARY)
os.chmod(f, 0o600); print(plistlib.load(open(f, 'rb')))
PY
python3 -I scripts/mkhfsx_j2.py "$OUT" "$S" --slack-mb "${J2_SLACK:-450.375}" --journal-mb 8 --mkdir dev --mkdir private/tmp
N=$(( $(stat -c %s "$OUT") / 512 )); echo "sektor: $N (harus = j2_emmc_len $SEKTOR)"
[ "$N" -eq "$SEKTOR" ] || { echo "ulangi dgn J2_SLACK=$(python3 -c "print(${J2_SLACK:-450.375}+($SEKTOR-$N)/2048)")"; exit 1; }
sha256sum "$OUT" | tee "$OUT.sha256"
