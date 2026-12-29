# Timer kevent milik launchd (pid 1): dipasang? berbunyi? QEMU --extra=-s.
#   J2K=KERNEL [J2SLIDE=0x..] J2T=600 gdb-multiarch -batch -x scripts/gdb/j2_ldtimer.py
import gdb, os, struct, subprocess, time
K = os.environ['J2K']; SL = int(os.environ.get('J2SLIDE', '0'), 16)
sy = {}
for l in subprocess.check_output(['llvm-nm-14', K], stderr=subprocess.DEVNULL, text=True).splitlines():
    p = l.split()
    if len(p) == 3: sy[p[2]] = int(p[0], 16)
gdb.execute('set pagination off'); gdb.execute('set architecture aarch64'); gdb.execute('target remote :1234')
inf = gdb.selected_inferior(); M = 2**64 - 1
u = lambda r: int(gdb.parse_and_eval('$' + r)) & M
def rd(a, n):
    try: return bytes(inf.read_memory(a, n))
    except Exception: return bytes(n)
q = lambda a: struct.unpack('<Q', rd(a, 8))[0]; d = lambda a: struct.unpack('<I', rd(a, 4))[0]
def now():
    for r in ('CNTVCT_EL0', 'CNTPCT_EL0', 'CNTVCT', 'CNTPCT'):
        try: return u(r)
        except Exception: pass
    return 0
if not SL:
    B = 0x100000000; L = open(os.path.expanduser('~/ipsw-j2-iphone6-1/stage8/sbin/launchd'), 'rb').read()
    gdb.execute('hbreak *%#x' % sy['_mach_syscall']); slide = None; t0 = time.time()
    while slide is None and time.time() - t0 < 300:
        gdb.execute('continue', to_string=True)
        pc = q(u('x0') + 264)
        lr = rd(u('x0') + 8 + 30 * 8, 8); lr = struct.unpack('<Q', lr)[0] if len(lr) == 8 else 0
        # cari frame launchd lewat rantai fp pengguna
        fp = struct.unpack('<Q', rd(u('x0') + 8 + 29 * 8, 8) or bytes(8))[0]
        for _ in range(24):
            if B <= lr < B + 0x8000000:
                c = rd(lr & ~0xfff, 64); o = L.find(c) if len(c) == 64 else -1
                if 0 <= o < 0x40000 and L.find(c, o + 1) < 0: slide = (lr & ~0xfff) - B - o; break
            f = rd(fp, 16)
            if len(f) < 16: break
            fp2, lr = struct.unpack('<QQ', f)
            if fp2 <= fp: break
            fp = fp2
    print('slide launchd', slide and hex(slide), '%.0f dtk' % (time.time() - t0), flush=True)
    gdb.execute('delete')
    SL = slide or 0
bp = {sy['_filt_timerattach']: 'PASANG', sy['_filt_timertouch']: 'UBAH', sy['_filt_timerexpire']: 'BUNYI'}
if SL: bp[0x1000182a0 + SL] = 'THROTTLE'; bp[0x1000183a0 + SL] = 'TIMER-THROTTLE'
for a in bp: gdb.execute('hbreak *%#x' % a)
t0 = time.time(); T = float(os.environ.get('J2T', '90')); oth = {}
while time.time() - t0 < T:
    try: gdb.execute('continue', to_string=True)
    except Exception as e: print('err', e); break
    pc = u('pc'); k = bp.get(pc); x = u('x0'); w = time.time() - t0
    if k is None: continue
    if 'THROTTLE' in k: print('%6.1f %s %s' % (w, k, rd(x + 0x460, 48).split(b'\0')[0].decode('latin1')), flush=True); continue
    kq = ((q(x + 32) - (1 << 64) if q(x + 32) >> 63 else q(x + 32)) >> 22) & M
    pid = d(q(kq + 80) + 96)
    if pid != 1: oth[k, pid] = oth.get((k, pid), 0) + 1; continue
    e = u('x1') if k != 'BUNYI' else x + 64
    print('%6.1f %-6s kn=%x id=%x flags=%x ff=%x data=%x ext0=%x ext1=%x now=%x' % (w, k, x, q(e), struct.unpack('<H', rd(e + 10, 2))[0], d(e + 16) if k != 'BUNYI' else d(x + 132), q(e + 20), q(e + 36), q(e + 44), now()), flush=True)
print('proses lain:', oth, flush=True)
try: gdb.execute('delete'); gdb.execute('detach')
except Exception as e: print(e)
