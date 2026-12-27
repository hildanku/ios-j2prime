#!/bin/bash
# Tunggu HP kembali ke TWRP (adb state=recovery) lalu simpan /proc/last_kmsg (log kernel; DRAM bertahan lewat reset WDT, HILANG bila baterai dicabut).
# Pakai: scripts/hp/hp_wait_twrp.sh OUT_KMSG [MAKS_MENIT=28]   (simpan di luar git, mis. ~/hp-logs/last_kmsg_passN.bin)
set -u
OUT=${1:?berkas keluaran}; MAX=${2:-28}
mkdir -p "$(dirname "$OUT")"
for i in $(seq 1 $((MAX*12))); do
  if [ "$(adb get-state 2>/dev/null)" = recovery ]; then
    echo "TWRP kembali setelah ~$((i*5)) dtk ($(date +%H:%M:%S))"; sleep 3
    adb exec-out 'cat /proc/last_kmsg' > "$OUT" 2>/dev/null
    echo "$(stat -c %s "$OUT") byte -> $OUT"; exit 0
  fi
  sleep 5
done
echo "TWRP tidak kembali dalam $MAX menit"; exit 1
