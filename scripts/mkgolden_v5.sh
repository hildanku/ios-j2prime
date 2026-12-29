#!/bin/bash
# Golden v5 = stage6 + dua preferensi yg menandai migrasi data SUDAH SELESAI. TIDAK menulis ke HP. Menggantikan mkgolden_v4.sh.
# Pakai: scripts/mkgolden_v5.sh [OUT.img]    (default ~/ipsw-j2-iphone6-1/root-v5j.img; butuh ~3,7 GB ruang)
# Di /private/var/mobile/Library/Preferences (mobile 501:501, 0600), nilai = build iOS (16H88):
#  com.apple.migration.plist  LastSystemVersion           dibaca datamigrator (-[DMEnvironment lastBuildVersionPref]) bila klien = DMPerformMigrationIfNeeded (backboardd)
#  com.apple.accountsd.plist  LastMigrationSystemVersion  dibaca accountsd (+[ACAccountMigrationLock isMigrationFinished]); bila tak cocok ia memanggil
#                             DMPerformMigration("accountsd needs migration to finish") = migrasi PAKSA tanpa cek versi (sebab v4 tetap migrasi, uji #18)
# Dibuang dari v4: ByHost/* (iOS memetakan CurrentHost+user ke plist biasa) dan com.apple.DataMigration.plist (itu berkas DMContext, bukan versi).
set -euo pipefail
cd "$(dirname "$0")/.."
ST=$HOME/ipsw-j2-iphone6-1; OUT=${1:-$ST/root-v5j.img}; BUILD=${J2_BUILD:-16H88}; S=$ST/stage8
[ -e "$S" ] || { rm -rf "$S.tmp"; cp -al "$ST/stage6" "$S.tmp"; mv "$S.tmp" "$S"; }      # stage8 utuh dipakai ulang
P=$S/private/var/mobile/Library/Preferences
python3 -I - "$P" "$BUILD" <<'PY'
import plistlib, sys, os
P, B = sys.argv[1:3]
for n, k in (('com.apple.migration', 'LastSystemVersion'), ('com.apple.accountsd', 'LastMigrationSystemVersion')):
    f = '%s/%s.plist' % (P, n)
    if os.path.lexists(f): os.unlink(f)          # lepas hardlink ke stage6
    plistlib.dump({k: B}, open(f, 'wb'), fmt=plistlib.FMT_BINARY); os.chmod(f, 0o600)
PY
ls -la "$P"
python3 -I scripts/mkhfsx_j2.py "$OUT" "$S" --slack-mb "${J2_SLACK:-485.98828125}" --journal-mb 8 --mkdir dev --mkdir private/tmp
N=$(( $(stat -c %s "$OUT") / 512 )); echo "sektor: $N (harus = j2_emmc_len 7588920)"; [ "$N" -eq 7588920 ]
sha256sum "$OUT" | tee "$OUT.sha256"
