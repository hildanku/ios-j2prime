#!/bin/bash
# Bangun M2: shim A32 (dari M1b, WDT 20 dtk di-kick oleh A64) + konsol layar A64 + TWRP. TIDAK mem-flash.
set -euo pipefail
cd "$(dirname "$0")/.."
MAIN=${1:-m2_main}   # m2_main (konsol) atau regdump (baca register display)
S1=phase4/m1b; S2=phase4/m2; O=$S2/out; mkdir -p $O
C32="--target=arm-none-eabi -mcpu=cortex-a53 -marm -mfloat-abi=soft -mno-unaligned-access"
C64="--target=aarch64-none-elf -mgeneral-regs-only -mstrict-align"
CF="-O2 -ffreestanding -fno-pic -fno-builtin -fno-stack-protector -Wall -Wextra"
clang $C32 $CF -c $S1/start32.S -o $O/start32.o
clang $C32 $CF -I$S1 -c $S1/shim.c -o $O/shim.o
arm-none-eabi-ld -nostdlib -static -N -Ttext=0x40004000 -e _start $O/start32.o $O/shim.o -o $O/shim.elf
arm-none-eabi-objcopy -O binary $O/shim.elf $O/shim.bin
clang $C64 $CF -c $S1/start64.S -o $O/start64.o
clang $C64 $CF -I$S1 -I$S2 -c $S2/$MAIN.c -o $O/$MAIN.o
aarch64-linux-gnu-ld -nostdlib -static -N -Ttext=0x40008000 -e _start $O/start64.o $O/$MAIN.o -o $O/m2.elf
aarch64-linux-gnu-objcopy -O binary $O/m2.elf $O/m2.bin
[ "$( (arm-none-eabi-nm -u $O/shim.elf; aarch64-linux-gnu-nm -u $O/m2.elf) | wc -l)" = 0 ] || { echo "simbol tak terdefinisi"; exit 1; }
python3 -I - <<PY
import struct
tw=open('bahan/twrp/extracted/recovery.img','rb').read()
ks,ka,rs,ra,ss,sa,ta,ps,dts,osv=struct.unpack('<10I',tw[8:48]); z=tw[ps:ps+ks]
assert z[0x24:0x28]==bytes.fromhex('18286f01') and ka==0x40004000
s=open('$O/shim.bin','rb').read(); h=open('$O/m2.bin','rb').read()
assert len(s)<=0x3f00 and len(h)<=0x10000, (len(s),len(h))
open('$O/kernel_$MAIN.bin','wb').write(s+b'\0'*(0x4000-len(s))+h+b'\0'*(0x20000-0x4000-len(h))+z)
print('shim %d B, m2 %d B'%(len(s),len(h)))
PY
python3 -I scripts/mkboot_j2.py bahan/twrp/extracted/recovery.img $O/kernel_$MAIN.bin $O/boot_$MAIN.img
sz=$(stat -c %s $O/boot_$MAIN.img); echo "boot_m2.img $sz B (batas 16777216)"; [ $sz -lt 16777216 ]
