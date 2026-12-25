#!/bin/bash
# Bangun M3f: loader lengkap (boot image) + kernel palsu + ADT + pack. TIDAK menulis ke HP.
set -euo pipefail
cd "$(dirname "$0")/.."
./scripts/build_m3.sh m3f_main
S=phase4/m3/fakekern; O=phase4/m3/out
C64="--target=aarch64-none-elf -mgeneral-regs-only -mstrict-align"
CF="-O2 -ffreestanding -fno-pic -fno-builtin -fno-stack-protector -Wall -Wextra"
clang $C64 $CF -c $S/start.S -o $O/fk_start.o
clang $C64 $CF -Iphase4/m1b -Iphase4/m2 -Iphase4/m3 -c $S/main.c -o $O/fk_main.o
aarch64-linux-gnu-ld -nostdlib -static -N -Ttext=0x44004000 -e _start $O/fk_start.o $O/fk_main.o -o $O/fakekern.elf
aarch64-linux-gnu-objcopy -O binary $O/fakekern.elf $O/fakekern.bin
[ "$(aarch64-linux-gnu-nm -u $O/fakekern.elf | wc -l)" = 0 ] || { echo "simbol tak terdefinisi"; exit 1; }
[ "$(aarch64-linux-gnu-nm $O/fakekern.elf | awk '$3=="_start"{print $1}')" = 0000000044004000 ] || { echo "_start bukan di awal"; exit 1; }
python3 -I scripts/mkadt_j2.py $O/j2.adt --product bahan/ipsw-iphone6-1-12.5.8/n51ap.adt
python3 -I scripts/check_adt_j2.py $O/j2.adt | grep -v '^OK' || true
python3 -I scripts/mkpack.py $O/pack_f.bin kern:$O/fakekern.bin:44004000 adt:$O/j2.adt:46000000
