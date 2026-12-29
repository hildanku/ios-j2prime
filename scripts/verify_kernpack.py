#!/usr/bin/env python3
"""Simulasi loader M3h di host: baca pack, bangun peta memori fisik, bandingkan dengan Mach-O.
Pakai: python3 -I scripts/verify_kernpack.py PACK KERNEL.macho"""
import struct, sys
KERN_LOAD, PHYS_BASE, MEM_SIZE, VIRT_BASE = 0x44004000, 0x44000000, 0x5b000000, 0xfffffff007000000
pack = open(sys.argv[1], 'rb').read(); kern = open(sys.argv[2], 'rb').read()
def fnv(b):
    h = 2166136261
    for (w,) in struct.iter_unpack('<I', b + b'\0' * (-len(b) % 4)): h = ((h ^ w) * 16777619) & 0xffffffff
    return h
assert pack[:4] == b'J2PK'
n = struct.unpack('<I', pack[8:12])[0]
tab = pack[16:16 + 32 * n]; assert fnv(tab) == struct.unpack('<I', pack[12:16])[0], 'hash tabel'
ents = {}
for i in range(n):
    name, off, nsec, size, load, h, ent = struct.unpack('<8sIIIIII', tab[i * 32:i * 32 + 32])
    name = name.split(b'\0')[0].decode()
    data = pack[off * 512:off * 512 + size]
    assert len(data) == size and fnv(data) == h, 'hash payload ' + name
    ents[name] = (load, data)
meta = ents['kmeta'][1]; magic, tlo, thi, elo, ehi, extent, nseg, _ = struct.unpack('<8I', meta)
assert magic == 0x31544d4b
text = tlo | thi << 32; entry = elo | ehi << 32
mem = bytearray(extent)               # [KERN_LOAD, KERN_LOAD+extent), nol-kan dulu seperti loader
for i in range(nseg):
    load, data = ents['k%d' % i]
    assert KERN_LOAD <= load and load + len(data) <= KERN_LOAD + extent, 'segmen di luar extent k%d' % i
    mem[load - KERN_LOAD:load - KERN_LOAD + len(data)] = data
# bandingkan dengan Mach-O: tiap segmen ber-filesize>0 harus ada di PA = KERN_LOAD + va - text
ncmds = struct.unpack('<I', kern[16:20])[0]; off = 32; ok = 0; covered = 0
for _ in range(ncmds):
    cmd, size = struct.unpack('<II', kern[off:off + 8])
    if cmd == 0x19:
        va, vs, fo, fs = struct.unpack('<4Q', kern[off + 24:off + 56])
        if fs:
            a = KERN_LOAD + va - text - KERN_LOAD
            assert mem[a:a + fs] == kern[fo:fo + fs], 'isi segmen beda @%#x' % va; ok += 1; covered += fs
        if vs: assert va - text + vs <= extent
    off += size
epa = KERN_LOAD + entry - text
assert 0 <= entry - text < extent
word = struct.unpack('<I', mem[epa - KERN_LOAD:epa - KERN_LOAD + 4])[0]
adt_pa = (KERN_LOAD + extent + 0x3fff) & ~0x3fff; adt = ents['adt'][1]
ba_pa = (adt_pa + len(adt) + 0x3fff) & ~0x3fff; top = ba_pa + 0x4000
print('segmen cocok: %d (%d byte), zerofill/gap %d byte' % (ok, covered, extent - covered))
print('text VA %#x -> PA %#x; entry VA %#x -> PA %#x (instruksi pertama %#010x)' % (text, KERN_LOAD, entry, epa, word))
print('extent %#x -> ADT PA %#x (%d B, hash ok), boot_args PA %#x, topOfKernelData %#x' % (extent, adt_pa, len(adt), ba_pa, top))
assert top + 0x1000000 <= PHYS_BASE + MEM_SIZE
print('deviceTreeP VA %#x; sisa RAM bebas setelah top: %d MiB' % (VIRT_BASE + adt_pa - PHYS_BASE, (PHYS_BASE + MEM_SIZE - top) >> 20))
print('VERIFIKASI OK')
