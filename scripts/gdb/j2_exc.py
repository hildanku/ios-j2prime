# Rekam pengecualian proses pengguna (SIGTRAP/SEGV/ABRT) di QEMU --extra=-s: jenis, register, tumpukan panggilan bersimbol dyld cache.
#   J2K=KERNEL J2DSC=0x<slide cache dari j2td_sym.py> [J2T=1500] gdb-multiarch -batch -x scripts/gdb/j2_exc.py
import gdb, bisect, os, pickle, struct, subprocess, time
sy = {}
for l in subprocess.run(['llvm-nm-14', os.environ['J2K']], stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, text=True).stdout.splitlines():
    p = l.split()
    if len(p) == 3: sy[p[2]] = int(p[0], 16)
A = pickle.load(open('/tmp/gd/dsc_syms.pkl', 'rb'))[0]; KS = [x[0] for x in A]; SL = int(os.environ['J2DSC'], 16)
def nm(v):
    if not 0x180000000 <= v - SL < 0x200000000: return '%#x' % v
    i = bisect.bisect_right(KS, v - SL) - 1; return '%#x %s+%#x' % (v - SL, A[i][1][:100], v - SL - A[i][0])
gdb.execute('set pagination off'); gdb.execute('set architecture aarch64'); gdb.execute('target remote :1234')
inf = gdb.selected_inferior(); u = lambda r: int(gdb.parse_and_eval('$' + r)) & (2**64 - 1)
def rd(a, n):
    try: return bytes(inf.read_memory(a, n))
    except Exception: return None
gdb.execute('hbreak *%#x' % sy['_exception_triage_thread']); t0 = time.time(); T = float(os.environ.get('J2T', '1500'))
while time.time() - t0 < T:
    try: gdb.execute('continue', to_string=True)
    except Exception as e: print('berhenti', e, flush=True); break
    if u('pc') != sy['_exception_triage_thread']: continue
    c = rd(u('x1'), 16); print('\nEXC jenis=%d kode=%s %s' % (u('x0') & 0xffffffff, [hex(x) for x in struct.unpack('<2Q', c)] if c else None, time.strftime('%T')), flush=True)
    tb = rd(u('x3'), 0x800) or b''
    for o in range(0, len(tb) - 8, 8):
        p = struct.unpack_from('<Q', tb, o)[0]; s = rd(p, 0x130) if p >> 36 == 0xfffffff else None
        if not s or not 40 < struct.unpack_from('<I', s, 4)[0] < 120: continue
        X = struct.unpack_from('<34Q', s, 8)
        if struct.unpack_from('<I', s, 272)[0] & 0xf or not 0x100000000 <= X[32] < 0x400000000: continue
        print(' pc', nm(X[32])); print(' lr', nm(X[30]))
        for i in range(29):
            b = rd(X[i], 160); t = (b or b'').split(b'\0')[0]
            print('  x%-2d %#x %s' % (i, X[i], repr(t.decode('latin1')) if len(t) > 5 and all(9 <= q < 127 for q in t) else ''))
        f = X[29]
        for _ in range(24):
            b = rd(f, 16)
            if not b: break
            f2, r = struct.unpack('<2Q', b); print('  <-', nm(r))
            if f2 <= f: break
            f = f2
        break
    gdb.execute('p 0', to_string=True); print(end='', flush=True)
