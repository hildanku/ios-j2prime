#!/bin/bash
set -u
D="$(dirname "$0")/../backups/20261225"; cd "$D" || exit 1
adb shell 'ls -l /dev/block/mmcblk0boot0 /dev/block/mmcblk0boot1' | tr -d '\r'
for p in mmcblk0boot0 mmcblk0boot1; do
  adb exec-out "cat /dev/block/$p" > "$p.bin"
  loc=$(md5sum "$p.bin" | awk '{print $1}')
  dev=$(adb shell "md5sum /dev/block/$p" | tr -d '\r' | awk '{print $1}')
  sz=$(stat -c %s "$p.bin"); [ "$loc" = "$dev" ] && [ "$sz" -gt 0 ] && st=OK || st=MISMATCH
  echo "$st $p $sz $loc" | tee -a MANIFEST.txt
done
# GPT utama: 1 MiB pertama dari mmcblk0 (PGPT); SGPT: 1 MiB terakhir
adb exec-out "dd if=/dev/block/mmcblk0 bs=512 count=2048 2>/dev/null" > mmcblk0_first1MiB.bin
loc=$(md5sum mmcblk0_first1MiB.bin | awk '{print $1}')
dev=$(adb shell "dd if=/dev/block/mmcblk0 bs=512 count=2048 2>/dev/null | md5sum" | tr -d '\r' | awk '{print $1}')
sz=$(stat -c %s mmcblk0_first1MiB.bin); [ "$loc" = "$dev" ] && [ "$sz" -eq 1048576 ] && st=OK || st=MISMATCH
echo "$st mmcblk0_first1MiB $sz $loc" | tee -a MANIFEST.txt
sha256sum *.bin > SHA256SUMS.txt; du -sh .
