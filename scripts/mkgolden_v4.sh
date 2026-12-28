#!/bin/bash
# Golden v4 = stage6 + preferensi yg menandai migrasi data SUDAH SELESAI (datamigrator melewatinya). TIDAK menulis ke HP.
# Pakai: scripts/mkgolden_v4.sh [OUT.img]    (default ~/ipsw-j2-iphone6-1/root-v4j.img; butuh ~3,3 GB ruang)
# Isi tambahan (milik mobile 501:501, berkas 0600, folder 0755), nilai LastSystemVersion = build iOS (16H88):
#  /private/var/mobile/Library/Preferences/com.apple.migration.plist                    (kCFPreferencesCurrentHost jatuh ke berkas biasa di iOS)
#  /private/var/mobile/Library/Preferences/ByHost/com.apple.migration.<UUID>.plist     (UUID besar + kecil; UUID = IOPlatformUUID dari patch 4500)
#  /private/var/mobile/Library/Preferences/com.apple.DataMigration.plist
# Sumber pola: ../NOTES.md (proyek sweet, 'ROOT CAUSE of the endless migration').
set -euo pipefail
cd "$(dirname "$0")/.."
OUT=${1:-$HOME/ipsw-j2-iphone6-1/root-v4j.img}
ST=$HOME/ipsw-j2-iphone6-1; BUILD=${J2_BUILD:-16H88}
UUID=${J2_UUID:-DADAABE2-5CC8-58EF-931E-AC4FBE6E862A}
rm -rf "$ST/stage7"; cp -al "$ST/stage6" "$ST/stage7"
P=$ST/stage7/private/var/mobile/Library/Preferences
# berkas yg akan diubah harus dilepas dari hardlink stage6 (cp -al berbagi inode); semua berkas di bawah baru
mkdir -p "$P/ByHost"; chmod 755 "$P/ByHost"
python3 -I - "$P" "$BUILD" "$UUID" <<'PY'
import plistlib, sys, os
P, B, U = sys.argv[1:4]
def w(path, d):
    if os.path.lexists(path): os.unlink(path)
    with open(path, 'wb') as f: plistlib.dump(d, f, fmt=plistlib.FMT_BINARY)
    os.chmod(path, 0o600)
w(P + '/com.apple.migration.plist', {'LastSystemVersion': B})
w(P + '/com.apple.DataMigration.plist', {'LastSystemVersion': B})
for u in (U.upper(), U.lower()):
    w(P + '/ByHost/com.apple.migration.%s.plist' % u, {'LastSystemVersion': B})
PY
ls -la "$P" "$P/ByHost" | head -30
python3 -I scripts/mkhfsx_j2.py "$OUT" "$ST/stage7" --slack-mb "${J2_SLACK:-485.98046875}" --journal-mb 8 --mkdir dev --mkdir private/tmp
ls -la "$OUT"; echo "sektor: $(( $(stat -c %s "$OUT") / 512 )) (batas p29 = j2_emmc_len 7588920)"
sha256sum "$OUT" | tee "$OUT.sha256"
