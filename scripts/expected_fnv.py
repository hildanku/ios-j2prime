#!/usr/bin/env python3
"""Hash FNV-1a per kata 32-bit (little-endian) tiap sektor 512 B dari sebuah berkas,
sama dengan fnv_words() di phase4/m3/emmc.h. Pakai: python3 -I scripts/expected_fnv.py FILE [N]"""
import struct, sys
d = open(sys.argv[1], 'rb').read(); n = int(sys.argv[2]) if len(sys.argv) > 2 else 16
for l in range(n):
    h = 2166136261
    for (w,) in struct.iter_unpack('<I', d[l*512:(l+1)*512]):
        h = ((h ^ w) * 16777619) & 0xffffffff
    print('LBA%08x fnv=%08x' % (l, h))
