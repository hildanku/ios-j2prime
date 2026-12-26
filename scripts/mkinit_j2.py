#!/usr/bin/env python3
"""Buat Mach-O arm64 statis mungil (tanpa libSystem/dyld) sebagai /sbin/launchd uji: tulis pesan ke fd 1 lalu exit(42).
Bukti bahwa kernel bisa mount root, exec binary Mach-O, dan menjalankan kode userland (panic 'initproc exited' memuat status 42).
Pakai: mkinit_j2.py OUT"""
import struct, sys

MSG = b"j2 init: userland alive (static arm64 Mach-O)\n"
PATH = b"/dev/console\0"
def movz(rd, imm): return 0xD2800000 | (imm << 5) | rd
def adr(rd, off): return 0x10000000 | ((off & 3) << 29) | (((off >> 2) & 0x7ffff) << 5) | rd
SVC80 = 0xD4001001
# Kernel tidak membuka fd 0-2 untuk init (launchd asli membukanya sendiri), jadi buka /dev/console dulu.
# open(path, O_RDWR) -> fd di x0; write(fd, msg, len); exit(42)
code_words = [None, movz(1, 2), movz(16, 5), SVC80,                              # 0..3 open
              None, movz(2, len(MSG)), movz(16, 4), SVC80,                       # 4..7 write(x0=fd, msg, len)
              movz(0, 42), movz(16, 1), SVC80, 0x14000000]                       # 8..11 exit(42); b .
data_off = len(code_words) * 4
code_words[0] = adr(0, data_off - 0 * 4)                                         # path tepat setelah kode
code_words[4] = adr(1, data_off + len(PATH) - 4 * 4)                             # pesan setelah path
code = b''.join(struct.pack('<I', w) for w in code_words)
code += PATH + MSG
PAGE = 0x4000; BASE = 0x100000000
def seg(name, vmaddr, vmsize, fileoff, filesize, prot):
    return struct.pack('<II16sQQQQiiII', 0x19, 72, name.ljust(16, b'\0'), vmaddr, vmsize, fileoff, filesize, prot, prot, 0, 0)
cmds = seg(b'__PAGEZERO', 0, BASE, 0, 0, 0)
cmds += seg(b'__TEXT', BASE, PAGE, 0, PAGE, 5)
CODE_OFF = 0x1000          # kode setelah header+load cmd, masih di dalam halaman TEXT pertama
entry = BASE + CODE_OFF
pc_idx = 32 * 2            # ARM_THREAD_STATE64 = 68 word32: x0..x28, fp, lr, sp (32 reg 64-bit), lalu pc, cpsr
words = [0] * 68
words[pc_idx] = entry & 0xffffffff; words[pc_idx + 1] = entry >> 32
cmds += struct.pack('<IIII', 0x5, 8 + 8 + 68 * 4, 6, 68) + struct.pack('<68I', *words)
ncmds = 3
header = struct.pack('<IiiIIIII', 0xfeedfacf, 0x0100000c, 0, 2, ncmds, len(cmds), 1, 0)   # EXECUTE, flags NOUNDEFS
img = (header + cmds).ljust(CODE_OFF, b'\0') + code
img = img.ljust(PAGE, b'\0')
open(sys.argv[1], 'wb').write(img)
print('%s: %d byte, entry %#x' % (sys.argv[1], len(img), entry), file=sys.stderr)
