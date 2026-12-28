"""Cari pemanggil (bl) sebuah alamat di satu image dyld cache; cetak fungsi pemanggil (simbol terdekat).
  python3 -I scripts/dsc_callers_j2.py IMAGE_SUBSTR 0xALAMAT [0xALAMAT2 ...]
Cache hasil objdump: /tmp/gd/dis_<image>.txt"""
import sys, os, re, bisect, pickle, importlib.util, subprocess, tempfile
sp = importlib.util.spec_from_file_location('dscio', os.path.join(os.path.dirname(os.path.abspath(__file__)), 'dsc_ioconnect_j2.py'))
d = importlib.util.module_from_spec(sp); sp.loader.exec_module(d)
img = d.find_img(sys.argv[1]); segs, _ = d.macho(img[0]); tva, tvs = segs['__TEXT']
cp = '/tmp/gd/dis_%s.txt' % re.sub(r'\W', '_', sys.argv[1])
if not os.path.exists(cp):
    t = tempfile.NamedTemporaryFile(delete=False); t.write(d.mm[d.a2o(tva):d.a2o(tva) + tvs]); t.close()
    open(cp, 'w').write(subprocess.run(['aarch64-linux-gnu-objdump', '-D', '-b', 'binary', '-m', 'aarch64', '--adjust-vma=%#x' % tva, t.name], capture_output=True, text=True).stdout)
syms = pickle.load(open('/tmp/gd/dsc_syms.pkl', 'rb'))[0]; keys = [s[0] for s in syms]
def nearest(a):
    k = bisect.bisect_right(keys, a) - 1; return '%s+%#x' % (syms[k][1], a - syms[k][0])
want = {int(x, 16) for x in sys.argv[2:]}
for l in open(cp):
    m = re.match(r'\s*([0-9a-f]+):\t\S+\s+(bl|b)\s+0x([0-9a-f]+)', l)
    if m and int(m.group(3), 16) in want:
        pc = int(m.group(1), 16); print('%#x %s -> %s' % (pc, nearest(pc), m.group(3)))
