#!/bin/bash
# Dari TWRP: tulis IMAGE (kelipatan 4096 B) ke userdata (mmcblk0p29) per potongan 512 MiB. DESTRUKTIF (menghapus data Android).
# Pakai: J2_CONFIRM_USERDATA=ya scripts/hp/hp_write_userdata.sh IMAGE SHA256_HARAPAN
# Wajib: user sudah memberi konfirmasi EKSPLISIT di sesi ini (nama partisi, ukuran, sha256) -> baru set J2_CONFIRM_USERDATA=ya.
# Pelajaran: (1) `adb exec-in dd` ~1 MB/s -> pakai push potongan ke /tmp HP (tmpfs 704 MB) + cek MD5; (2) busybox dd TWRP 32-bit gagal `Invalid argument`
# pada seek >= 2 GiB -> untuk offset >= 2 GiB pakai `losetup -o <offset> /dev/block/loop0 /dev/block/mmcblk0p29`; (3) cek KODE KELUAR tiap dd
# (skrip lama hanya tail -1 dan diam-diam melewatkan 3 potongan); (4) drop_caches sebelum baca-balik.
set -u
IMG=${1:?image}; EXPECT=${2:?sha256 harapan}
[ "${J2_CONFIRM_USERDATA:-}" = ya ] || { echo "butuh J2_CONFIRM_USERDATA=ya (konfirmasi eksplisit user)"; exit 9; }
[ "$(adb get-state)" = recovery ] || { echo "HP bukan di TWRP"; exit 1; }
SIZE=$(stat -c %s "$IMG"); [ $((SIZE % 4096)) -eq 0 ] || { echo "ukuran bukan kelipatan 4096"; exit 1; }
TOT=$((SIZE / 4096)); CH=131072
PSZ=$(adb shell cat /sys/block/mmcblk0/mmcblk0p29/size | tr -d '\r'); [ $((SIZE / 512)) -le "$PSZ" ] || { echo "image ($((SIZE/512)) sektor) > partisi ($PSZ)"; exit 1; }
B=/dev/block/platform/mtk-msdc.0/11230000.msdc0/by-name
[ "$(adb shell readlink $B/userdata | tr -d '\r')" = /dev/block/mmcblk0p29 ] || { echo "userdata BUKAN p29 - berhenti"; exit 1; }
[ "$(sha256sum "$IMG" | cut -d' ' -f1)" = "$EXPECT" ] || { echo "sha256 image lokal != harapan - berhenti"; exit 1; }
adb shell 'losetup -d /dev/block/loop0 2>/dev/null; true'
echo "mulai $(date +%H:%M:%S): $TOT blok"
for ((i = 0; i * CH < TOT; i++)); do
  skip=$((i * CH)); n=$CH; [ $((skip + n)) -gt $TOT ] && n=$((TOT - skip)); off=$((skip * 4096))
  dd if="$IMG" of=/tmp/j2chunk.bin bs=4096 skip=$skip count=$n status=none || exit 2
  L=$(md5sum /tmp/j2chunk.bin | cut -d' ' -f1)
  adb push /tmp/j2chunk.bin /tmp/j2chunk.bin >/dev/null 2>&1 || { echo "push gagal potongan $i"; exit 3; }
  H=$(adb shell md5sum /tmp/j2chunk.bin | tr -d '\r' | cut -d' ' -f1); [ "$L" = "$H" ] || { echo "MD5 push potongan $i BEDA"; exit 4; }
  if [ $off -lt 2147483648 ]; then
    CMD="dd if=/tmp/j2chunk.bin of=/dev/block/mmcblk0p29 bs=4096 seek=$skip conv=fsync >/tmp/j2dd.log 2>&1; echo DDRC=\$?; tail -1 /tmp/j2dd.log"
  else
    CMD="losetup -o $off /dev/block/loop0 /dev/block/mmcblk0p29 && { dd if=/tmp/j2chunk.bin of=/dev/block/loop0 bs=4096 conv=fsync >/tmp/j2dd.log 2>&1; echo DDRC=\$?; tail -1 /tmp/j2dd.log; sync; echo 3 > /proc/sys/vm/drop_caches; echo RB=\$(dd if=/dev/block/loop0 bs=4096 count=$n 2>/dev/null | md5sum | cut -d' ' -f1); losetup -d /dev/block/loop0; } || echo DDRC=99"
  fi
  R=$(adb shell "$CMD; rm -f /tmp/j2chunk.bin" | tr -d '\r')
  echo "$R" | grep -q '^DDRC=0$' || { echo "dd GAGAL potongan $i: $R"; exit 5; }
  if [ $off -ge 2147483648 ]; then RB=$(echo "$R" | sed -n 's/^RB=//p'); [ "$RB" = "$L" ] || { echo "baca-balik potongan $i BEDA"; exit 6; }; fi
  echo "potongan $i OK ($((skip + n))/$TOT blok) $(date +%H:%M:%S)"
done
adb shell sync; adb shell 'echo 3 > /proc/sys/vm/drop_caches'
echo "baca-balik penuh ..."
RBALL=$(adb shell "dd if=/dev/block/mmcblk0p29 bs=4096 count=$TOT 2>/dev/null | sha256sum" | tr -d '\r' | cut -d' ' -f1)
[ "$RBALL" = "$EXPECT" ] && echo "SELESAI: sha256 baca-balik COCOK ($RBALL)" || { echo "GAGAL: sha256 baca-balik $RBALL != $EXPECT"; exit 7; }
