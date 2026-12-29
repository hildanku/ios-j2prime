# Kenapa launchd (iOS 12.5.8, pid 1) tak me-respawn? QEMU jalan dgn --extra=-s. Mencegat fungsi keputusan spawn `service_can_spawn`
# (VA file 0x1000206c8: x0=service, w1=alasan, x2=domain) dan pemasang throttle (0x1000182a0), cetak nama + medan yg diperiksa.
#   J2USC=<VA _mach_syscall> gdb-multiarch -batch -x scripts/gdb/j2_launchdq.py
import gdb, os, struct, time
L = open(os.path.expanduser('~/ipsw-j2-iphone6-1/stage8/sbin/launchd'), 'rb').read()
B = 0x100000000; CAN = 0x1000206c8; THR = 0x1000182a0; TMR = 0x1000183a0
gdb.execute('set pagination off'); gdb.execute('set architecture aarch64'); gdb.execute('target remote :1234')
inf = gdb.selected_inferior()
u = lambda r: int(gdb.parse_and_eval('$' + r)) & (2**64 - 1)
def rd(a, n):
    try: return bytes(inf.read_memory(a, n))
    except Exception: return b''
s = lambda a: rd(a, 64).split(b'\0')[0].decode('latin1')
gdb.execute('hbreak *%#x' % int(os.environ['J2USC'], 16)); slide = None; t0 = time.time()
while slide is None and time.time() - t0 < 300:
    gdb.execute('continue', to_string=True)
    q = rd(u('x0') + 264, 8); pc = struct.unpack('<Q', q)[0] if len(q) == 8 else 0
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
for a in (CAN, THR, TMR): gdb.execute('hbreak *%#x' % (a + slide))
n = 0; T = float(os.environ.get('J2T', '600'))
while time.time() - t0 < T:
    try: gdb.execute('continue', to_string=True)
    except Exception as e: print('err', e); break
    pc = u('pc') - slide
    if rd(u('pc'), 16) != L[pc - B:pc - B + 16]: continue
    x = u('x0'); nm = s(x + 0x460)
    if pc == CAN:
        d = u('x2'); h = struct.unpack('<H', rd(x + 308, 2))[0]; qn = struct.unpack('<H', rd(x + 276, 2))[0]; od = struct.unpack('<I', rd(d + 152, 4))[0]
        print('CAN %-46s alasan=%d belum_aktif=%d belum_quiesce=%d ondemand_only=%d diimpor=%d domain=%s' % (nm, u('x1') & 0xffffffff, h >> 1 & 1, qn, od, h >> 2 & 1, s(d + 0x3a8)), flush=True)
    elif pc == THR: print('THROTTLE %s jalan=%d' % (nm, u('x1')), flush=True)
    else: print('TIMER-THROTTLE %s' % nm, flush=True)
gdb.execute('delete'); gdb.execute('detach')
