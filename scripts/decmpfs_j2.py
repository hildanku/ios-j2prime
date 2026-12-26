#!/usr/bin/env python3
"""Pulihkan isi berkas yang dikompres APFS/HFS+ (decmpfs tipe 4 = zlib di resource fork) hasil ekstraksi 7zz.
7zz menulis berkas kosong + 'NAMA:com.apple.decmpfs' + 'NAMA:com.apple.ResourceFork'. Skrip ini menulis ulang NAMA.
Tipe lain (3 = zlib inline, 7/8 = LZVN) belum didukung dan dilaporkan.
Pakai: python3 -I decmpfs_j2.py BERKAS [BERKAS...]  (path tanpa akhiran ':com.apple...')"""
import struct, sys, zlib, os

def restore(path):
    h = open(path + ':com.apple.decmpfs', 'rb').read()
    magic, typ, usize = struct.unpack('<4sIQ', h[:16])
    if magic != b'fpmc':
        raise SystemExit('%s: bukan decmpfs (%r)' % (path, magic))
    if typ == 3:                                   # zlib inline
        body = h[16:]
        out = body[1:] if body[:1] == b'\xff' else zlib.decompress(body)
    elif typ == 4:                                 # zlib di resource fork
        r = open(path + ':com.apple.ResourceFork', 'rb').read()
        data_off = struct.unpack('>I', r[0:4])[0]
        n = struct.unpack('<I', r[data_off + 4:data_off + 8])[0]
        out = b''
        for i in range(n):
            off, ln = struct.unpack('<II', r[data_off + 8 + 8 * i:data_off + 16 + 8 * i])
            blk = r[data_off + 4 + off:data_off + 4 + off + ln]
            out += blk[1:] if blk[:1] == b'\xff' else zlib.decompress(blk)
    else:
        raise SystemExit('%s: tipe decmpfs %d belum didukung' % (path, typ))
    if len(out) != usize:
        raise SystemExit('%s: ukuran %d != %d' % (path, len(out), usize))
    mode = os.stat(path).st_mode
    open(path, 'wb').write(out)
    os.chmod(path, mode)
    print('%s: %d byte (tipe %d)' % (path, len(out), typ), file=sys.stderr)

for p in sys.argv[1:]:
    restore(p)
