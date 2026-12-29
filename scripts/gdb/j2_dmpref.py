# Nilai apa yang dibandingkan datamigrator (LastSystemVersion vs build)? Dipakai pada QEMU yang jalan dengan --extra=-s:
#   gdb-multiarch -batch -x scripts/gdb/j2_dmpref.py      (env J2DSC = dyld_shared_cache_arm64)
# Slide cache dicari dengan mencocokkan byte kode di sekitar PC userland dengan berkas cache. Alamat = iOS 12.5.8 iPhone6,1.
import gdb, os, mmap, struct, time
DSC = os.environ.get('J2DSC', os.path.expanduser('~/ipsw-j2-iphone6-1/stage7/System/Library/Caches/com.apple.dyld/dyld_shared_cache_arm64'))
f = open(DSC, 'rb'); mm = mmap.mmap(f.fileno(), 0, access=mmap.ACCESS_READ)
gdb.execute('set pagination off'); gdb.execute('set architecture aarch64'); gdb.execute('target remote :1234')
inf = gdb.selected_inferior()
def u(r): return int(gdb.parse_and_eval('$' + r)) & (2**64 - 1)
def rd(a, n):
    try: return bytes(inf.read_memory(a, n))
    except Exception: return b''
def cfs(p):
    if not p: return 'nil'
    if p >> 63: return 'tagged %#x' % p
    b = rd(p, 64)
    if len(b) < 64: return '%#x ?' % p
    fl = struct.unpack_from('<Q', b, 8)[0]
    if fl & 0x60 == 0: s = b[17:17 + b[16]]
    else:
        q = struct.unpack_from('<Q', b, 16)[0]; s = rd(q, 64).split(b'\0')[0]
    return '%#x %r' % (p, s)
slide = None; t0 = time.time()
# mach_syscall(state): x0 = arm_saved_state_t; pc pengguna di +264 (alamat kernel dl52334; ganti lewat env J2USC)
USC = int(os.environ.get('J2USC', '0xfffffff0071dcbb0'), 16)
gdb.execute('hbreak *%#x' % USC)
while slide is None:
    gdb.execute('continue', to_string=True)
    q = rd(u('x0') + 264, 8); pc = struct.unpack('<Q', q)[0] if len(q) == 8 else 0
    if 0x180000000 <= pc < 0x2c0000000:
        c = rd((pc & ~3) - 4, 48); k = mm.find(c) if len(c) == 48 else -1
        if k >= 0 and mm.find(c, k + 1) < 0: slide = pc - 4 - (0x180000000 + k)
gdb.execute('delete')
print('slide', hex(slide) if slide is not None else None, flush=True)
BP = {0x183da3e3c: '_DMPerformMigration (klien)', 0x183da5e8c: 'lastBuildVersionPref ->', 0x183da6b48: 'isBuildVersion', 0x183da5e9c: 'setLastBuildVersionPref',
      0x183da603c: 'setUserDataDispositionPref', 0x183da5448: 'runPluginAtPath'}
import pickle, bisect
try: _a = pickle.load(open('/tmp/gd/dsc_syms.pkl', 'rb'))[0]; _k = [q[0] for q in _a]
except Exception: _a = None
def nm(x):
    x &= 0xfffffffff
    if _a is None or x - slide < 0x180000000 or x - slide > 0x1c0000000: return 'app %#x' % x
    q = bisect.bisect_right(_k, x - slide) - 1; return '%s+%#x' % (_a[q][1], x - slide - _a[q][0])
def bt():
    print('      <-', nm(u('x30')))
    fp = u('x29')
    for _ in range(14):
        b = rd(fp, 16)
        if len(b) < 16: break
        fp2, lr = struct.unpack('<QQ', b); print('      <-', nm(lr))
        if fp2 <= fp: break
        fp = fp2
for a in BP: gdb.execute('hbreak *%#x' % (a + slide))
n = 0
while n < 60:
    try: gdb.execute('continue')
    except gdb.error as e:            # halaman cache belum dipetakan di proses ini: lewati satu instruksi lalu lanjut
        continue
    n += 1
    pc = u('pc') - slide
    print('%.0fs' % (time.time() - t0), BP.get(pc, hex(pc)), end=' ')
    if pc == 0x183da3e3c: print('checkNecessity =', u('x0') & 1, 'plugin =', cfs(u('x1')), flush=True); bt()
    elif pc == 0x183da5448: print(cfs(u('x2')), flush=True)
    elif pc == 0x183da5e8c: print('x0 =', cfs(u('x0')), flush=True)
    elif pc == 0x183da6b44: print('x0 =', cfs(u('x0')), flush=True)
    elif pc == 0x183da6b48: print('kini =', cfs(u('x2')), '| terakhir =', cfs(u('x3')), flush=True); 
    else: print('x0=%#x x2=%#x' % (u('x0'), u('x2')), flush=True)
