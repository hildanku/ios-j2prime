#!/bin/bash
# Golden v12 = v11 (stage13) + /System/Library/PreferenceBundles (isi menu Settings, dibuang sejak v3 demi ruang). TIDAK menulis ke HP.
# Pakai: scripts/mkgolden_v12.sh [OUT.img]    (default ~/ipsw-j2-iphone6-1/root-v12j.img); J2_SLACK=MiB
# Berkas diambil dari rootfs2 (hasil ekstrak IPSW) dan didekompresi (decmpfs) dulu. Ukuran image TETAP 7588920 sektor: slack dikurangi.
set -euo pipefail
cd "$(dirname "$0")/.."
ST=$HOME/ipsw-j2-iphone6-1; OUT=${1:-$ST/root-v12j.img}; S=$ST/stage14; SEKTOR=7588920; R=System/Library/PreferenceBundles
[ -e "$ST/stage13" ] && [ -e "$ST/rootfs2/$R" ] || { echo "butuh stage13 (mkgolden_v11.sh) dan rootfs2"; exit 1; }
if [ ! -e "$S" ]; then
  rm -rf "$S.tmp"; cp -al "$ST/stage13" "$S.tmp"; cp -a "$ST/rootfs2/$R" "$S.tmp/$R"
  find "$S.tmp/$R" -name '*:com.apple.decmpfs' -print0 | sed -z 's/:com\.apple\.decmpfs$//' | xargs -0 python3 -I scripts/decmpfs_j2.py > "$ST/v12-decmpfs.log" 2>&1
  if grep -qi gagal "$ST/v12-decmpfs.log"; then grep -i gagal "$ST/v12-decmpfs.log" | head; exit 1; fi
  find "$S.tmp/$R" -name '*:com.apple.*' -delete
  mv "$S.tmp" "$S"
fi
du -sh "$S/$R"
python3 -I scripts/mkhfsx_j2.py "$OUT" "$S" --slack-mb "${J2_SLACK:-300}" --journal-mb 8 --mkdir dev --mkdir private/tmp
N=$(( $(stat -c %s "$OUT") / 512 )); echo "sektor: $N (harus = j2_emmc_len $SEKTOR)"
[ "$N" -eq "$SEKTOR" ] || { echo "ulangi dgn J2_SLACK=$(python3 -c "print(${J2_SLACK:-300}+($SEKTOR-$N)/2048)")"; exit 1; }
sha256sum "$OUT" | tee "$OUT.sha256"
