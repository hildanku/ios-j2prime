#!/bin/bash
# Bangun payload M1 (shim32 + hello64) dan boot.img uji. TIDAK mem-flash.
set -euo pipefail
cd "$(dirname "$0")/.."
O=phase4/m1/out; mkdir -p $O
clang --target=arm-none-eabi -mcpu=cortex-a53 -marm -c phase4/m1/shim32.S -o $O/shim32.o
arm-none-eabi-ld -nostdlib -static -Ttext=0 -e _start $O/shim32.o -o $O/shim32.elf
arm-none-eabi-objcopy -O binary $O/shim32.elf $O/shim32.bin
clang --target=aarch64-none-elf -mgeneral-regs-only -c phase4/m1/hello64.S -o $O/hello64.o
aarch64-linux-gnu-ld -nostdlib -static -Ttext=0 -e _start $O/hello64.o -o $O/hello64.elf
aarch64-linux-gnu-objcopy -O binary $O/hello64.elf $O/hello64.bin
# shim di 0x40004000, program AArch64 di 0x40008000 => offset 0x4000
python3 -I - <<PY
s=open('$O/shim32.bin','rb').read(); h=open('$O/hello64.bin','rb').read()
assert len(s) <= 0x4000
open('$O/kernel_m1.bin','wb').write(s + b'\0'*(0x4000-len(s)) + h)
print('shim32 %d B, hello64 %d B, kernel_m1 %d B' % (len(s), len(h), 0x4000+len(h)))
PY
python3 -I scripts/mkboot_j2.py bahan/stock-boot-recovery/boot.img $O/kernel_m1.bin $O/boot_m1.img
