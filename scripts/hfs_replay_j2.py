#!/usr/bin/env python3
"""Putar ulang jurnal HFS+ pada SALINAN image (bukan di HP), supaya 7zz bisa membacanya. Pakai: python3 -I hfs_replay_j2.py SALINAN.img"""
import struct, sys
f = open(sys.argv[1], "r+b")
f.seek(1024); vh = f.read(512)
bs = struct.unpack_from(">I", vh, 40)[0]
f.seek(struct.unpack_from(">I", vh, 12)[0] * bs)
base = struct.unpack_from(">Q", f.read(180), 36)[0]
f.seek(base); H = f.read(48)
magic, endian, start, end, size, blh, cks, jhs = struct.unpack_from("<IIQQQIII", H)
assert magic == 0x4A4E4C78 and endian == 0x12345678


def rd(o, n):
    out = b""
    while n:
        if o >= size:
            o = jhs + (o - size)
        k = min(n, size - o)
        f.seek(base + o); out += f.read(k); o += k; n -= k
    return out, (o if o < size else jhs + o - size)


o, tx, nb = start, 0, 0
last = {}
while o != end:
    h, o2 = rd(o, blh)
    mx, num, used, _, fl = struct.unpack_from("<HHiii", h)
    assert 0 < num <= mx and used >= blh, ("kepala transaksi rusak", hex(o), num, mx, used)
    for i in range(1, num):
        bn, sz = struct.unpack_from("<QI", h, 16 + 16 * i)
        if bn == 0xFFFFFFFFFFFFFFFF:
            _, o2 = rd(o2, sz); continue
        d, o2 = rd(o2, sz)
        f.seek(bn * jhs); f.write(d); nb += 1
    o = o2; tx += 1
f.seek(base); f.write(H[:8] + struct.pack("<QQ", end, end) + H[24:])
f.flush()
print("jurnal: %d kelompok, %d blok diputar" % (tx, nb))
