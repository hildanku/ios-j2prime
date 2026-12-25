#!/bin/bash
set -u
D="$(dirname "$0")/../backups/20261225"; mkdir -p "$D"; cd "$D"
adb exec-out 'cat /proc/partitions' > partitions.txt
: > MANIFEST.txt
for p in nvram nvdata EFS proinfo seccfg lk protect1 protect2 secro para PERSISTENT STEADY PARAM keystore omekeystore efuse tee1 md1img md1dsp BOTA0 BOTA1 BOTA2 RESERVE2; do
  adb exec-out "cat /dev/block/platform/*/by-name/$p 2>/dev/null || cat /dev/block/platform/*/*/by-name/$p" > "$p.bin"
  loc=$(md5sum "$p.bin" | cut -d' ' -f1)
  dev=$(adb shell "md5sum /dev/block/platform/*/by-name/$p 2>/dev/null || md5sum /dev/block/platform/*/*/by-name/$p" | tr -d '\r' | awk '{print $1}' | head -1)
  sz=$(stat -c %s "$p.bin")
  if [ "$loc" = "$dev" ] && [ "$sz" -gt 0 ]; then st=OK; else st=MISMATCH; fi
  echo "$st $p $sz $loc"  | tee -a MANIFEST.txt
done
sha256sum *.bin > SHA256SUMS.txt
echo; du -sh .; echo "folder: $D"
