#!/bin/bash
# Dari TWRP (adb root): tulis PACK ke cache (mmcblk0p27) dan LOADER ke boot (mmcblk0p14) dgn penjaga identitas partisi + MD5 push + MD5 baca-balik.
# Pakai: scripts/hp/hp_flash_bootcache.sh PACK_H.BIN BOOT_M3H_MAIN.IMG     (TIDAK me-reboot; lakukan `adb reboot` sendiri)
# Izin: boot+cache boleh (lihat HANDOFF 'STATUS SEKARANG'); JANGAN dijalankan bila ada HOLD.
set -u
PACK=${1:?pack}; LOADER=${2:?loader}
B=/dev/block/platform/mtk-msdc.0/11230000.msdc0/by-name
[ "$(adb get-state)" = recovery ] || { echo "HP bukan di TWRP (adb state != recovery)"; exit 1; }
PS=$(stat -c %s "$PACK"); PB=$(( (PS + 4095) / 4096 )); LS=$(stat -c %s "$LOADER"); LB=$(( (LS + 4095) / 4096 ))
L1=$(md5sum "$PACK" | cut -d' ' -f1); L2=$(md5sum "$LOADER" | cut -d' ' -f1)
adb push "$PACK" /tmp/j2_pack.bin >/dev/null && adb push "$LOADER" /tmp/j2_loader.img >/dev/null || { echo "push gagal"; exit 2; }
H1=$(adb shell md5sum /tmp/j2_pack.bin | tr -d '\r' | cut -d' ' -f1); H2=$(adb shell md5sum /tmp/j2_loader.img | tr -d '\r' | cut -d' ' -f1)
[ "$L1" = "$H1" ] && [ "$L2" = "$H2" ] || { echo "MD5 push BEDA - berhenti"; exit 3; }
adb shell "
[ \"\$(readlink $B/cache)\" = /dev/block/mmcblk0p27 ] || { echo 'cache BUKAN p27'; exit 1; }
[ \"\$(readlink $B/boot)\" = /dev/block/mmcblk0p14 ] || { echo 'boot BUKAN p14'; exit 1; }
dd if=/tmp/j2_pack.bin of=/dev/block/mmcblk0p27 bs=4096 conv=fsync 2>&1 | tail -1; echo DDRC1=\$?
dd if=/tmp/j2_loader.img of=/dev/block/mmcblk0p14 bs=4096 conv=fsync 2>&1 | tail -1; echo DDRC2=\$?
sync; echo 3 > /proc/sys/vm/drop_caches
echo CRB=\$(dd if=/dev/block/mmcblk0p27 bs=4096 count=$PB 2>/dev/null | head -c $PS | md5sum | cut -d' ' -f1)
echo BRB=\$(dd if=/dev/block/mmcblk0p14 bs=4096 count=$LB 2>/dev/null | head -c $LS | md5sum | cut -d' ' -f1)
" | tr -d '\r' | tee /tmp/j2_flash.out
CRB=$(sed -n 's/^CRB=//p' /tmp/j2_flash.out); BRB=$(sed -n 's/^BRB=//p' /tmp/j2_flash.out)
[ "$CRB" = "$L1" ] && [ "$BRB" = "$L2" ] && echo "OK: baca-balik cache dan boot COCOK" || { echo "GAGAL: baca-balik beda (cache $CRB/$L1, boot $BRB/$L2)"; exit 4; }
