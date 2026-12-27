#!/usr/bin/env python3
"""Peta panggilan IOKit sebuah image di dyld shared cache iOS 12 (offline, tanpa HP):
  python3 -I scripts/dsc_ioconnect_j2.py NAMA_IMAGE_SUBSTRING [--exports IMAGE2]
Langkah: (1) baca tabel image + mapping cache, (2) urai export trie IOKit -> alamat IOConnect*/IOService*/IORegistry*,
(3) bongkar __TEXT image target dgn objdump, (4) utk tiap `bl` ke fungsi itu cetak fungsi terdekat (simbol lokal, dari /tmp/gd/dsc_syms.pkl bila ada)
dan nilai konstan terakhir yg ditulis ke w1 (selektor untuk IOConnectCall*, tipe untuk IOServiceOpen). Tak ada nilai yg dikarang: hanya apa yg terbaca."""
import sys, struct, mmap, subprocess, tempfile, re, bisect, os, pickle
P = os.path.expanduser('~/ipsw-j2-iphone6-1/stage2/System/Library/Caches/com.apple.dyld/dyld_shared_cache_arm64')
f = open(P, 'rb'); mm = mmap.mmap(f.fileno(), 0, access=mmap.ACCESS_READ)
mo, mc, io_, ic = struct.unpack_from('<IIII', mm, 16)
maps = [struct.unpack_from('<QQQII', mm, mo + i * 32) for i in range(mc)]
def a2o(a):
    for ad, sz, fo, _, _ in maps:
        if ad <= a < ad + sz: return fo + a - ad
    raise KeyError(hex(a))
imgs = []
for i in range(ic):
    ad, mt, ino, po, _ = struct.unpack_from('<QQQII', mm, io_ + i * 32)
    pe = mm.find(b'\0', po); imgs.append((ad, mm[po:pe].decode()))
def find_img(sub):
    c = [x for x in imgs if sub in x[1]]
    if not c: sys.exit('image tak ditemukan: ' + sub)
    return c[0]
def uleb(b, o):
    r = s = 0
    while True:
        x = b[o]; o += 1; r |= (x & 0x7f) << s; s += 7
        if not x & 0x80: return r, o
def macho(addr):
    o = a2o(addr); n = struct.unpack_from('<I', mm, o + 16)[0]; p = o + 32; segs = {}; ex = None
    for _ in range(n):
        cmd, sz = struct.unpack_from('<II', mm, p)
        if cmd == 0x19:
            nm = mm[p + 8:p + 24].split(b'\0')[0].decode(); va, vs = struct.unpack_from('<QQ', mm, p + 24); segs[nm] = (va, vs)
        elif cmd in (0x22, 0x80000022):
            ex = struct.unpack_from('<II', mm, p + 40)
        elif cmd == 0x80000033:
            ex = struct.unpack_from('<II', mm, p + 8)
        p += sz
    return segs, ex
def exports(addr):
    segs, ex = macho(addr); out = {}
    if not ex: return out
    b = mm[ex[0]:ex[0] + ex[1]]
    def walk(o, pre):
        ts, o2 = uleb(b, o)
        if ts:
            fl, q = uleb(b, o2)
            if not fl & 8:
                av, q = uleb(b, q); out[pre] = addr + av
        cc = b[o2 + ts] if ts else b[o2]
        q = o2 + ts + 1
        for _ in range(cc):
            e = b.index(b'\0', q); lab = b[q:e].decode(); co, q = uleb(b, e + 1); walk(co, pre + lab)
    walk(0, '')
    return out
if __name__ == '__main__':
    tgt = find_img(sys.argv[1]); iok = find_img('IOKit.framework/Versions/A/IOKit')
    ex = exports(iok[0])
    want = {n: a for n, a in ex.items() if re.match(r'_?(IOConnect|IOServiceOpen|IOServiceGetMatching|IOServiceMatching|IORegistryEntry|IOServiceAddMatching|IOServiceAddInterest|IOMasterPort|IOBSDNameMatching|IOServiceNameMatching)', n)}
    print('IOKit exports dipakai:', len(want), 'dari', len(ex), file=sys.stderr)
    rev = {a: n for n, a in want.items()}
    segs, _ = macho(tgt[0]); tva, tvs = segs['__TEXT']
    code = mm[a2o(tva):a2o(tva) + tvs]
    t = tempfile.NamedTemporaryFile(delete=False); t.write(code); t.close()
    asm = subprocess.run(['aarch64-linux-gnu-objdump', '-D', '-b', 'binary', '-m', 'aarch64', '--adjust-vma=%#x' % tva, t.name], capture_output=True, text=True).stdout
    syms = keys = None
    if os.path.exists('/tmp/gd/dsc_syms.pkl'):
        syms = pickle.load(open('/tmp/gd/dsc_syms.pkl', 'rb'))[0]; keys = [s[0] for s in syms]
    def nearest(a):
        if not syms: return '?'
        k = bisect.bisect_right(keys, a) - 1; return '%s+%#x' % (syms[k][1], a - syms[k][0])
    lines = [l for l in asm.splitlines() if ':\t' in l]; w1 = {}; w2 = {}; wr = {3: {}, 4: {}, 5: {}, 6: {}}; res = []; adrp = {}; x0s = {}
    for i, l in enumerate(lines):
        m = re.match(r'\s*([0-9a-f]+):\t\S+\s+(.*)$', l)
        if not m: continue
        pc = int(m.group(1), 16); ins = m.group(2).split('//')[0].strip()
        mm1 = re.match(r'(?:mov|orr)\s+w1,\s*(?:wzr,\s*)?#?(0x[0-9a-f]+|\d+)$', ins)
        if mm1: w1[pc] = int(mm1.group(1), 0)
        mm2 = re.match(r'(?:mov|orr)\s+w2,\s*(?:wzr,\s*)?#?(0x[0-9a-f]+|\d+)$', ins)
        if mm2: w2[pc] = int(mm2.group(1), 0)
        for rn in (3, 4, 5, 6):
            mr_ = re.match(r'(?:mov|orr)\s+[wx]%d,\s*(?:[wx]zr,\s*)?#?(0x[0-9a-f]+|\d+)$' % rn, ins)
            if mr_: wr[rn][pc] = int(mr_.group(1), 0)
        ma = re.match(r'adrp\s+x0,\s*0x([0-9a-f]+)', ins)
        if ma: adrp[0] = int(ma.group(1), 16)
        md = re.match(r'add\s+x0,\s*x0,\s*#(0x[0-9a-f]+|\d+)', ins)
        if md and 0 in adrp:
            try:
                sa = adrp[0] + int(md.group(1), 0); so = a2o(sa); x0s[pc] = mm[so:mm.find(b'\0', so)].decode('latin1')[:60]
            except Exception: pass
        mb = re.match(r'bl\s+0x([0-9a-f]+)', ins)
        if mb and int(mb.group(1), 16) in rev:
            sel = None; strv = None; fn = rev[int(mb.group(1), 16)]; ar = {}
            tab = w2 if fn.endswith('IOServiceOpen') else w1
            for back in range(i - 1, max(0, i - 14), -1):
                mb2 = re.match(r'\s*([0-9a-f]+):', lines[back]); pp = int(mb2.group(1), 16) if mb2 else 0
                if sel is None and pp in tab: sel = tab[pp]
                if strv is None and pp in x0s: strv = x0s[pp]
                for rn in (3, 4, 5, 6):
                    if rn not in ar and pp in wr[rn]: ar[rn] = wr[rn][pp]
            res.append((pc, fn, sel, strv, ar))
    for pc, fn, sel, strv, ar in res:
        extra = ' '.join('x%d=%#x' % (k, v) for k, v in sorted(ar.items())) if fn.startswith('_IOConnectCall') else ''
        print('%#x %-28s sel/tipe=%-8s %s%s  %s' % (pc, fn, ('%#x' % sel) if sel is not None else '?', nearest(pc), ('  str=%r' % strv) if strv else '', extra))
    print('total panggilan:', len(res), file=sys.stderr)
