#!/bin/bash
# Unduh artefak GitHub Actions secara RESUMABLE (koneksi ke blob storage sering lambat/putus; `gh run download` sering macet).
# Pakai: scripts/hp/dl_artifact.sh RUN_ID NAMA_ARTEFAK OUT.zip   (mis. 52136251685 kernel-MT6737T /tmp/k.zip)
# Token `gh auth token` hanya dikirim ke api.github.com (untuk mendapat URL bertanda tangan); curl ke host blob TANPA token.
# Lalu: python3 -I -c "import zipfile;zipfile.ZipFile('OUT.zip').extractall('DIR')"
set -u
RUN=${1:?RUN_ID}; NAME=${2:?nama artefak}; OUT=${3:?out.zip}
REPO=${J2_REPO:-hildanku/ios-j2prime}
AID=$(gh api repos/$REPO/actions/runs/$RUN/artifacts --jq ".artifacts[]|select(.name==\"$NAME\")|.id")
SZ=$(gh api repos/$REPO/actions/runs/$RUN/artifacts --jq ".artifacts[]|select(.name==\"$NAME\")|.size_in_bytes")
[ -n "$AID" ] || { echo "artefak $NAME tak ada di run $RUN"; exit 2; }
echo "artefak $AID ukuran $SZ"
rm -f "$OUT"
for t in $(seq 1 25); do
  LOC=$(curl -sI -H "Authorization: Bearer $(gh auth token)" -H "Accept: application/vnd.github+json" https://api.github.com/repos/$REPO/actions/artifacts/$AID/zip | tr -d '\r' | sed -n 's/^[Ll]ocation: //p')
  [ -z "$LOC" ] && { echo "tak dapat location"; sleep 3; continue; }
  curl -sL -C - --max-time 100 -o "$OUT" "$LOC"
  python3 -I -c "import zipfile;assert zipfile.ZipFile('$OUT').testzip() is None" 2>/dev/null && { echo "zip utuh setelah $t percobaan ($(stat -c %s "$OUT") B)"; exit 0; }
  echo "percobaan $t: $(stat -c %s "$OUT" 2>/dev/null) / $SZ"
done
exit 1
