#!/bin/bash
# Golden v8 = v6/v7 (stage9) + /Library/Audio dan /Library/Wallpaper dikembalikan (dibuang sejak v3/stage6 demi ruang). TIDAK menulis ke HP.
# Pakai: scripts/mkgolden_v8.sh [OUT.img]    (default ~/ipsw-j2-iphone6-1/root-v8j.img); J2_DISABLE="label ..."; J2_SLACK=MiB
# Sebab: tanpa /Library/Audio/Plug-Ins/HAL/VirtualAudio.plugin, GetVirtualAudioPlugin() gagal dan mediaserverd berhenti (assertion, SIGTRAP) di
# AudioSessionInfo::AddPropertyListener. bluetoothd dinonaktifkan: tanpa chip BT ia keluar-hidup terus (respawn launchd kini jalan).
set -euo pipefail
cd "$(dirname "$0")/.."
ST=$HOME/ipsw-j2-iphone6-1; OUT=${1:-$ST/root-v8j.img}; S=$ST/stage10; SEKTOR=7588920
[ -e "$ST/stage9" ] && [ -e "$ST/stage5/Library/Audio" ] || { echo "butuh stage9 (mkgolden_v6.sh) dan stage5"; exit 1; }
[ -e "$S" ] || { mkdir "$S.tmp"; cp -al "$ST/stage9/." "$S.tmp/"; for d in Audio Wallpaper; do cp -al "$ST/stage5/Library/$d" "$S.tmp/Library/$d"; done; mv "$S.tmp" "$S"; }
python3 -I - "$S/private/var/db/com.apple.xpc.launchd/disabled.plist" ${J2_DISABLE:-com.apple.fairplayd.H2 com.apple.CommCenter com.apple.bluetoothd} <<'PY'
import plistlib, sys, os
f = sys.argv[1]
if os.path.lexists(f): os.unlink(f)      # lepas dari hardlink stage9
plistlib.dump({k: True for k in sys.argv[2:]}, open(f, 'wb')); os.chmod(f, 0o644); print(open(f).read())
PY
python3 -I scripts/mkhfsx_j2.py "$OUT" "$S" --slack-mb "${J2_SLACK:-450.3828125}" --journal-mb 8 --mkdir dev --mkdir private/tmp
N=$(( $(stat -c %s "$OUT") / 512 )); echo "sektor: $N (harus = j2_emmc_len $SEKTOR)"
[ "$N" -eq "$SEKTOR" ] || { echo "ulangi dgn J2_SLACK=$(python3 -c "print(${J2_SLACK:-450.3828125}+($SEKTOR-$N)/2048)")"; exit 1; }
sha256sum "$OUT" | tee "$OUT.sha256"
