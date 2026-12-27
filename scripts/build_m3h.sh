#!/bin/bash
# Bangun M3h: loader Mach-O (boot image) + pack dari kernel Mach-O. TIDAK menulis ke HP.
# Pakai: scripts/build_m3h.sh [KERNEL.macho]   (default kernel-src/built/mt6737t.unstripped)
set -euo pipefail
cd "$(dirname "$0")/.."
K=${1:-kernel-src/built/mt6737t.unstripped}; O=phase4/m3/out
./scripts/build_m3.sh m3h_main
python3 -I scripts/mkadt_j2.py $O/j2.adt --product bahan/ipsw-iphone6-1-12.5.8/n51ap.adt --timebase 26000000
python3 -I scripts/check_adt_j2.py $O/j2.adt | grep -v '^OK' || true
python3 -I scripts/mkkernpack.py $O/pack_h.bin "$K" $O/j2.adt
python3 -I scripts/verify_kernpack.py $O/pack_h.bin "$K"
