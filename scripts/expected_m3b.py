#!/usr/bin/env python3
"""Nilai hash yang diharapkan untuk phase4/m3/m3b_main.c, dihitung dari backup.
Pakai: python3 -I scripts/expected_m3b.py   (dijalankan dari akar folder proyek)"""
import struct
M = 0xffffffff
def fnv(h, data):
    for (w,) in struct.iter_unpack('<I', data):
        h = ((h ^ w) * 16777619) & M
    return h
INIT = 2166136261
first = open('backups/20261225/mmcblk0_first1MiB.bin', 'rb').read()
for l in range(0, 2048, 64):
    print('H %08x %08x' % (l, fnv(INIT, first[l*512:(l+64)*512])))
lk = open('backups/20261225/lk.bin', 'rb').read()[:4096*512]
nv = open('backups/20261225/nvram.bin', 'rb').read()
# A/B/D gabungan layar: hall = (hall ^ h) * prime per chunk, mulai dari INIT
def comb(chunks):
    a = INIT
    for h in chunks: a = ((a ^ h) * 16777619) & M
    return a
a = comb(fnv(INIT, first[l*512:(l+64)*512]) for l in range(0, 2048, 64))
print('DONE A %08x' % a)
hl = fnv(INIT, lk)
print('DONE B/C lk %08x' % comb([hl]))
for i in range(4):
    print('H %08x %08x' % (16384 + i*4096, fnv(INIT, nv[i*4096*512:(i+1)*4096*512])))
print('DONE D %08x' % comb(fnv(INIT, nv[i*4096*512:(i+1)*4096*512]) for i in range(4)))
