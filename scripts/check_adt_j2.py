#!/usr/bin/env python3
"""Periksa ADT terhadap yang DIBACA xnu-4903 saat boot awal (lihat phase4/M4-DESIGN.md).
Pakai: python3 -I scripts/check_adt_j2.py FILE.adt   (kode keluar 1 bila ada yang gagal)"""
import os, struct, sys
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../../tools'))
import adt
root, end = adt.parse(open(sys.argv[1], 'rb').read())
raw = open(sys.argv[1], 'rb').read()
bad = 0
def chk(ok, msg):
    global bad
    print(('OK   ' if ok else 'GAGAL'), msg); bad += (not ok)
P = lambda n, k: dict((a, c) for a, f, c in n.props).get(k)
def find(n, key, val):                       # DTFindEntry(key, val): pencarian pra-urut seluruh pohon
    if P(n, key) == val: return n
    for c in n.children:
        r = find(c, key, val)
        if r: return r
def path(p):                                 # DTLookupEntry("/a/b")
    n = root
    for part in [x for x in p.split('/') if x]:
        n = next((c for c in n.children if P(c, 'name') == part.encode() + b'\0'), None)
        if n is None: return None
    return n
chk(end == len(raw), f'ADT utuh: parse habis di {end} dari {len(raw)} B')
chk(P(root, 'target-type') and P(root, 'model'), 'device-tree: target-type & model ada')
ch = path('/chosen'); chk(ch is not None, '/chosen ada')
for k in ('dram-base', 'dram-size'): chk(ch and P(ch, k) and len(P(ch, k)) == 8, f'/chosen/{k} (u64)')
chk(path('/chosen/memory-map') is not None, '/chosen/memory-map ada (BootCLUT dicari; opsional)')
cpus = path('/cpus'); chk(cpus is not None and cpus.children, '/cpus + anak')
running = 0; ids = []
for c in cpus.children if cpus else []:
    st = P(c, 'state'); chk(st is not None and P(c, 'reg') and len(P(c, 'reg')) in (4, 8), f'{P(c, "name")}: state & reg')
    ids.append(struct.unpack('<I', P(c, 'cpu-id'))[0]); running += (st == b'running\0')
    for k in ('timebase-frequency', 'clock-frequency'): chk(P(c, k) is not None, f'{P(c, "name")}: {k}')
chk(running == 1, f'tepat satu cpu "running" (boot cpu): {running}'); chk(sorted(ids) == list(range(len(ids))), f'cpu-id unik 0..n-1: {ids}')
io = find(root, 'name', b'arm-io\0'); chk(io is not None, 'DTFindEntry(name, arm-io)')
chk(io and P(io, 'device_type') is not None, 'arm-io device_type (gPESoCDeviceType)')
rg = P(io, 'ranges') if io else None
chk(rg is not None and len(rg) >= 16 and struct.unpack('<Q', rg[8:16])[0] != 0, 'arm-io ranges[1] = basis SoC fisik != 0 (%s)' % (hex(struct.unpack('<Q', rg[8:16])[0]) if rg else '-'))
ic = find(root, 'interrupt-controller', b'master\0'); chk(ic is not None and P(ic, 'reg') and len(P(ic, 'reg')) >= 16, 'interrupt-controller="master" + reg (u64 offset,size)')
tm = find(root, 'device_type', b'timer\0'); chk(tm is not None and P(tm, 'reg') and len(P(tm, 'reg')) >= 16, 'device_type="timer" + reg')
chk(path('/defaults') is not None, '/defaults ada (pmap-max-asids opsional)')
print('product:', 'ada' if path('/product') else 'TIDAK ADA (butuh N51AP DeviceTree)')
sys.exit(1 if bad else 0)
