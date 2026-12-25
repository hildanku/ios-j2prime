#!/bin/bash
# Bangun M3e: loader (boot image) + stub EL1 + pack J2PK. TIDAK mem-flash/menulis ke HP.
set -euo pipefail
cd "$(dirname "$0")/.."
./scripts/build_m3.sh m3e_main
S=phase4/m3/stub; O=phase4/m3/out
C64="--target=aarch64-none-elf -mgeneral-regs-only -mstrict-align"
CF="-O2 -ffreestanding -fno-pic -fno-builtin -fno-stack-protector -Wall -Wextra"
clang $C64 $CF -c $S/stub_start.S -o $O/stub_start.o
clang $C64 $CF -Iphase4/m1b -Iphase4/m2 -c $S/stub_main.c -o $O/stub_main.o
aarch64-linux-gnu-ld -nostdlib -static -N -Ttext=0x60000000 -e _start $O/stub_start.o $O/stub_main.o -o $O/stub.elf
aarch64-linux-gnu-objcopy -O binary $O/stub.elf $O/stub.bin
[ "$(aarch64-linux-gnu-nm -u $O/stub.elf | wc -l)" = 0 ] || { echo "simbol tak terdefinisi"; exit 1; }
[ "$(aarch64-linux-gnu-nm $O/stub.elf | awk '$3=="_start"{print $1}')" = 0000000060000000 ] || { echo "_start bukan di awal"; exit 1; }
python3 -I scripts/mkpack.py $O/pack_stub.bin stub:$O/stub.bin:60000000
