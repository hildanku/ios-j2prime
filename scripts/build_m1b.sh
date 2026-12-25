#!/bin/bash
# Bangun M1b: shim A32 (0x40004000) + hello A64 (0x40008000) + zImage TWRP
# (0x40024000), dibungkus boot.img dengan ramdisk/DT TWRP. TIDAK mem-flash.
set -euo pipefail
cd "$(dirname "$0")/.."
S=phase4/m1b; O=$S/out; mkdir -p $O
C32="--target=arm-none-eabi -mcpu=cortex-a53 -marm -mfloat-abi=soft -mno-unaligned-access"
C64="--target=aarch64-none-elf -mgeneral-regs-only -mstrict-align"
CF="-O2 -ffreestanding -fno-pic -fno-builtin -fno-stack-protector -Wall -Wextra"
clang $C32 $CF -c $S/start32.S -o $O/start32.o
clang $C32 $CF -c $S/shim.c   -o $O/shim.o
arm-none-eabi-ld -nostdlib -static -N -Ttext=0x40004000 -e _start $O/start32.o $O/shim.o -o $O/shim.elf
arm-none-eabi-objcopy -O binary $O/shim.elf $O/shim.bin
clang $C64 $CF -c $S/start64.S -o $O/start64.o
clang $C64 $CF -c $S/hello64.c -o $O/hello64.o
aarch64-linux-gnu-ld -nostdlib -static -N -Ttext=0x40008000 -e _start $O/start64.o $O/hello64.o -o $O/hello64.elf
aarch64-linux-gnu-objcopy -O binary $O/hello64.elf $O/hello64.bin
for e in shim hello64; do
  u=$( (arm-none-eabi-nm -u $O/shim.elf; aarch64-linux-gnu-nm -u $O/hello64.elf) | wc -l ); [ "$u" = 0 ] || { echo "simbol tak terdefinisi"; exit 1; }
done
python3 -I - <<PY
import struct
tw=open('bahan/twrp/extracted/recovery.img','rb').read()
ks,ka,rs,ra,ss,sa,ta,ps,dts,osv=struct.unpack('<10I',tw[8:48])
zimg=tw[ps:ps+ks]                         # kernel TWRP (zImage)
assert zimg[0x24:0x28]==bytes.fromhex('18286f01') and ka==0x40004000
s=open('$O/shim.bin','rb').read(); h=open('$O/hello64.bin','rb').read()
assert len(s)<=0x3f00, len(s)             # tumpukan A32 di 0x40007f00
assert len(h)<=0x10000, len(h)
blob=s+b'\0'*(0x4000-len(s))+h+b'\0'*(0x20000-0x4000-len(h))+zimg
open('$O/kernel_m1b.bin','wb').write(blob)
print('shim %d B, hello64 %d B, zImage TWRP %d B, blob %d B'%(len(s),len(h),len(zimg),len(blob)))
PY
python3 -I scripts/mkboot_j2.py bahan/twrp/extracted/recovery.img $O/kernel_m1b.bin $O/boot_m1b.img
sz=$(stat -c %s $O/boot_m1b.img); echo "boot_m1b.img $sz B (batas partisi 16777216)"; [ $sz -lt 16777216 ]
