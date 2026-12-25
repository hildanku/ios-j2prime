#!/usr/bin/env python3
"""Bangun 'pack' J2PK untuk loader tahap-2 (ditulis mentah ke awal partisi cache, p27).
Pakai: python3 -I scripts/mkpack.py OUT.bin NAMA:BERKAS:ALAMAT_MUAT_HEX[:OFFSET_ENTRY_HEX] [...]
Tata letak: sektor 0 = header; tiap payload mulai di sektor kelipatan 8 (4 KiB).
Header (little-endian): magic 'J2PK', ver=1, n, fnv(tabel entri); lalu tiap entri 32 B:
name[8], off_sec, nsec, size_bytes, load_addr, fnv32(kata, payload dipad 0 ke 4 B), entry_off (offset lompat dari load_addr; 0 = awal)."""
import struct, sys
def fnv(d):
    h = 2166136261
    for (w,) in struct.iter_unpack('<I', d):
        h = ((h ^ w) * 16777619) & 0xffffffff
    return h
out = sys.argv[1]; ents = []; blobs = []; off = 8
for a in sys.argv[2:]:
    f = a.split(':'); name, path, load = f[:3]; ent = int(f[3], 16) if len(f) > 3 else 0
    d = open(path, 'rb').read(); size = len(d)
    d += b'\0' * (-len(d) % 512); nsec = len(d) // 512
    ents.append(struct.pack('<8sIIIIII', name.encode(), off, nsec, size, int(load, 16), fnv(d[:size + (-size % 4)]), ent))
    blobs.append((off, d)); off += (nsec + 7) // 8 * 8
tab = b''.join(ents); assert len(tab) <= 480
hdr = struct.pack('<4sIII', b'J2PK', 1, len(ents), fnv(tab + b'\0' * (-len(tab) % 4))) + tab
img = bytearray(hdr.ljust(512 * 8, b'\0'))
for o, d in blobs:
    img += b'\0' * (o * 512 - len(img)); img += d
open(out, 'wb').write(img); print('pack %d B, %d entri' % (len(img), len(ents)))
