"""Simbolisasi dump `j2_threaddump` dari teks log (strings last_kmsg).  python3 -I scripts/j2td_sym.py LOG.txt [PID ...]
Slide cache = pc `_mach_msg_trap` (berakhiran ...0f4) - 0x180a580f4; alamat <0x180000000 dicetak mentah (biner app, slide ASLR)."""
import sys, re, pickle, bisect
a, _ = pickle.load(open('/tmp/gd/dsc_syms.pkl', 'rb')); keys = [s[0] for s in a]
txt = open(sys.argv[1], errors='ignore').read().splitlines()
want = set(sys.argv[2:])
slide = None
for l in txt:
    m = re.search(r'pc=(0x[0-9a-f]+)', l)
    if m and l.startswith('j2td[') and (int(m.group(1), 16) & 0xfff) == 0x0f4:
        slide = int(m.group(1), 16) - 0x180a580f4; break
print('slide cache = %#x' % slide)
def nm(x):
    if x < 0x180000000: return 'app %#x' % x
    u = x - slide; k = bisect.bisect_right(keys, u) - 1; return '%s+%#x' % (a[k][1][:110], u - a[k][0])
cur = False
for l in txt:
    m = re.match(r'j2td\[(\d+)\] (\S+) thr=(\d+) state=(\S+) ev=(\S+) pc=(0x[0-9a-f]+)', l)
    if m:
        cur = (not want) or m.group(1) in want
        if cur: print('\n[%s] %s thr=%s state=%s ev=%s pc=%s' % (m.group(1), m.group(2), m.group(3), m.group(4), m.group(5), nm(int(m.group(6), 16))))
        continue
    m = re.match(r'j2tdbt\[(\d+)\] (\d+) (\d+) lr=(0x[0-9a-f]+)', l)
    if m and cur and ((not want) or m.group(1) in want): print('   %s %s' % (m.group(3), nm(int(m.group(4), 16))))
