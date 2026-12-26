#!/usr/bin/env python3
"""Simbolisasi kasar laporan crash .ips (CrashReporter iOS 12) memakai simbol lokal dyld shared cache.
  python3 -I scripts/ips_sym_j2.py LAPORAN.ips [...]
Butuh /tmp/gd/dsc_syms.pkl (buat dgn scripts/dsc_syms_j2.py). Slide dihitung dari daftar 'Binary Images' di laporan
(alamat muat nyata) dibanding alamat tak-ter-slide image di cache. Nama = simbol lokal TERDEKAT (sering menyesatkan; lokal != ekspor)."""
import bisect, pickle, re, sys
syms, imgs = pickle.load(open('/tmp/gd/dsc_syms.pkl', 'rb'))
keys = [s[0] for s in syms]
ia = sorted(imgs); ik = [i[0] for i in ia]
byname = {i[1]: i[0] for i in imgs}
def sym(u):
    k = bisect.bisect_right(keys, u) - 1
    return "%s+%#x" % (syms[k][1], u - syms[k][0])
for fn in sys.argv[1:]:
    txt = open(fn, errors='replace').read()
    slide = None
    for m in re.finditer(r'^(0x[0-9a-f]+) - 0x[0-9a-f]+ \S+ arm64\s+<[0-9a-f]+> (/\S+)$', txt, re.M):
        if m.group(2) in byname:
            slide = int(m.group(1), 16) - byname[m.group(2)]; break
    print("=====", fn, "slide=%s" % (hex(slide) if slide is not None else '?'))
    def S(a):
        if slide is None: return "%#x" % a
        u = a - slide
        if 0x180000000 <= u < 0x280000000:
            k = bisect.bisect_right(ik, u) - 1
            return "%s!%s" % (ia[k][1].split('/')[-1], sym(u))
        return "app:%#x" % a
    m = re.search(r'^Last Exception Backtrace:\n\(([^)]*)', txt, re.M)
    if m:
        print("Last Exception Backtrace:")
        for a in m.group(1).split():
            print("   ", S(int(a, 16)))
    m = re.search(r'^Thread \d+ Crashed:\n((?:\d+ .*\n)+)', txt, re.M)
    if m:
        print("Crashed thread:")
        for l in m.group(1).splitlines():
            a = int(re.search(r'(0x[0-9a-f]+) 0x', l).group(1), 16)
            print("   ", l.split()[0], S(a))
