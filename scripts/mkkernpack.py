#!/usr/bin/env python3
"""Bangun pack J2PK untuk loader M3h dari kernel Mach-O (xnu-4903) + ADT.
Pakai: python3 -I scripts/mkkernpack.py OUT.pack KERNEL.macho ADT.adt [--phys 0x44004000] [--keep DIR]
Tiap segmen LC_SEGMENT_64 ber-filesize>0 jadi entri k0..kN (alamat muat = phys + vmaddr - vm_teks). Entri 'kmeta'
(32 B: magic 'KMT1', vm teks lo/hi, entry lo/hi dari LC_UNIXTHREAD, extent byte (termasuk zerofill), jumlah segmen)
dimuat ke area scratch. Entri 'adt' dimuat loader tepat di atas kernel (alamat dihitung loader, bukan dari pack)."""
import os, struct, subprocess, sys, tempfile
args = [a for a in sys.argv[1:] if not a.startswith('--')]
opt = dict(zip([a for a in sys.argv[1:] if a.startswith('--')], [None] * 9))
phys = 0x44004000
if '--phys' in sys.argv: phys = int(sys.argv[sys.argv.index('--phys') + 1], 16); args.remove(sys.argv[sys.argv.index('--phys') + 1])
out, kern, adt = args[:3]
d = open(kern, 'rb').read()
magic, cpu, sub, ftype, ncmds, sizeofcmds, flags, _ = struct.unpack('<8I', d[:32])
assert magic == 0xfeedfacf and cpu == 0x0100000c, 'bukan Mach-O arm64'
off = 32; segs = []; entry = None
for _ in range(ncmds):
    cmd, size = struct.unpack('<II', d[off:off + 8])
    if cmd == 0x19:
        name = d[off + 8:off + 24].split(b'\0')[0].decode()
        vmaddr, vmsize, fileoff, filesize = struct.unpack('<4Q', d[off + 24:off + 56])
        segs.append((name, vmaddr, vmsize, fileoff, filesize))
    elif cmd == 0x5:
        flavor, count = struct.unpack('<II', d[off + 8:off + 16]); assert flavor == 6      # ARM_THREAD_STATE64
        entry = struct.unpack('<Q', d[off + 16 + 32 * 8:off + 16 + 33 * 8])[0]
    off += size
text = next(s for s in segs if s[0] == '__TEXT')[1]
load = [s for s in segs if s[4] > 0 and s[2] > 0]
extent = max(s[1] + s[2] for s in segs if s[2] > 0) - text
extent = (extent + 0x3fff) & ~0x3fff
tmp = tempfile.mkdtemp(prefix='kp_')
ents = []
for i, (name, va, vs, fo, fs) in enumerate(load):
    p = os.path.join(tmp, 'k%d.bin' % i); open(p, 'wb').write(d[fo:fo + fs])
    ents.append('k%d:%s:%x' % (i, p, phys + va - text))
    print('  k%d %-16s va=%#x pa=%#x file=%#x..%#x vmsize=%#x' % (i, name, va, phys + va - text, fo, fo + fs, vs), file=sys.stderr)
meta = os.path.join(tmp, 'kmeta.bin')
open(meta, 'wb').write(struct.pack('<8I', 0x31544d4b, text & 0xffffffff, text >> 32, entry & 0xffffffff, entry >> 32, extent, len(load), 0))
ents.append('kmeta:%s:43e00000' % meta)
ents.append('adt:%s:0' % adt)
print('text va %#x entry va %#x extent %#x (%d MiB) entry pa %#x' % (text, entry, extent, extent >> 20, phys + entry - text), file=sys.stderr)
mk = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'mkpack.py')
subprocess.run([sys.executable, '-I', mk, out] + ents, check=True)
