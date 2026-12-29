# QEMU jalan dgn --extra=-s + j2_threaddump/j2_tdevery: alihkan dump ulang (patch 4300, tabel `brief`) ke proses lain dan kosongkan log ramoops.
#   J2K=KERNEL.macho J2NAMES=backboardd,mediaserverd,SpringBoard gdb-multiarch -batch -x scripts/gdb/j2_tdswitch.py
# Hanya memori guest QEMU yg diubah. Nama yg tak ada sebagai string kernel ditulis menimpa string `installcoordinat`/`containermanage` (<=15 huruf). Tabel `brief` = 4 nama + NULL.
import gdb, os, struct
d = open(os.environ['J2K'], 'rb').read()
segs = []; off = 32
for _ in range(struct.unpack_from('<I', d, 16)[0]):
    c, s = struct.unpack_from('<II', d, off)
    if c == 0x19: segs.append(struct.unpack_from('<4Q', d, off + 24))
    off += s
def f2v(o):
    for va, vs, fo, fs in segs:
        if fo <= o < fo + fs: return va + o - fo
def ptrs(name):          # semua VA string yg tepat = name
    r = []; k = d.find(b'\0' + name + b'\0')
    while k >= 0: r.append(f2v(k + 1)); k = d.find(b'\0' + name + b'\0', k + 1)
    return r
spare = [ptrs(b'installcoordinat')[0], ptrs(b'containermanage')[0]]; tulis = []
def pick(q):
    r = ptrs(q.encode())
    if r: return r[0]
    a = spare.pop(0); tulis.append((a, q.encode()[:15] + b'\0')); return a
tab = None
for a in ptrs(b'SpringBoard'):
    for b in ptrs(b'lsd'):
        k = d.find(struct.pack('<QQ', a, b))
        if k >= 0: tab = f2v(k); sb = a
assert tab, 'tabel brief tak ditemukan'
names = os.environ.get('J2NAMES', 'backboardd,mediaserverd,SpringBoard').split(',')[:4]
gdb.execute('set pagination off'); gdb.execute('set architecture aarch64'); gdb.execute('target remote :1234')
inf = gdb.selected_inferior()
v = [pick(n) for n in names] + [0] * (5 - len(names))
pa = lambda va: va - 0xfffffff007000000 + 0x44000000      # tulis lewat alamat fisik (teks kernel RO di VA)
gdb.execute('maintenance packet Qqemu.PhyMemMode:1', to_string=True)
for a, b in tulis: inf.write_memory(pa(a), b)
inf.write_memory(pa(tab), struct.pack('<5Q', *v))
inf.write_memory(0x43fce004, struct.pack('<II', 0, 0))      # log ramoops kosong lagi
gdb.execute('maintenance packet Qqemu.PhyMemMode:0', to_string=True)
print('tabel', hex(tab), 'isi', [hex(x) for x in struct.unpack('<5Q', bytes(inf.read_memory(tab, 40)))])
gdb.execute('detach')
