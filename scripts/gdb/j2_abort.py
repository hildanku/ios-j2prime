# Tangkap sinyal fatal (SIGABRT/SIGBUS/SIGSEGV/SIGILL/SIGTRAP) yang dikirim kernel ke proses user (psignal_internal) dan cetak:
# nomor sinyal, nama proses (heuristik: string ASCII di struct proc), os_reason (namespace/code) bila ada, serta backtrace user (pc, lr, rantai fp).
# Alamat utk kernel mt6737t_fh2 (cari ulang: scripts/kdis.py KERNEL --sym psignal_internal). Offset proc/thread = heuristik seperti j2_crash.py.
import gdb, struct, re, os
PS = int(os.environ.get('J2PS', '0xfffffff00743f970'), 16)
MAXN = int(os.environ.get('J2N', '14')); SIGS = {4, 5, 6, 7, 8, 10, 11}
gdb.execute("set pagination off"); gdb.execute("hbreak *%#x" % PS)
inf = gdb.selected_inferior(); M = 2**64 - 1
def u(r): return int(gdb.parse_and_eval(r)) & M
def rd(a, l):
    try: return bytes(inf.read_memory(a, l))
    except Exception: return None
n = 0
while n < MAXN:
    gdb.execute("continue")
    p = u("$x0"); th = u("$x2"); sig = u("$x4") & 0xffffffff; rsn = u("$x5")
    if sig not in SIGS: continue
    pb = rd(p, 0x700) or b''
    strs = [s.decode('latin1') for s in re.findall(rb'[\x20-\x7e]{4,}', pb)][:4]
    ns = code = None
    if rsn:
        r = rd(rsn, 24)
        if r: ns, code = struct.unpack_from('<I', r, 4)[0], struct.unpack_from('<Q', r, 8)[0]
    cur = u("$x3") if False else None
    # thread: x2 bisa NULL (psignal proses) -> pakai current_thread (TPIDR_EL1 = $TPIDR_EL1 tak tersedia; pakai $x? ) -> cari lewat sp kernel? sederhana: coba th, bila 0 lewati BT
    print("SIG %d proc=%#x strs=%s reason ns=%s code=%s thread=%#x" % (sig, p, strs, ns, hex(code) if code is not None else None, th), flush=True)
    found = None
    tb = rd(th, 0x800) if th else None
    if tb:
        for off in range(0, 0x800 - 8, 8):
            q = struct.unpack_from('<Q', tb, off)[0]
            if q >> 36 != 0xfffffff: continue
            s = rd(q, 0x130)
            if not s: continue
            hdr = struct.unpack_from('<2I', s, 0)
            pc = struct.unpack_from('<Q', s, 264)[0]; cpsr = struct.unpack_from('<I', s, 272)[0]
            if 40 < hdr[1] < 120 and (cpsr & 0xf) == 0 and 0x100000000 <= pc < 0x400000000:
                found = (off, q, s); break
    if found:
        off, q, s = found
        X = struct.unpack_from('<34Q', s, 8)
        fr = [X[32], X[30]]; f = X[29]
        for _ in range(16):
            b = rd(f, 16)
            if not b or f == 0: break
            a, r = struct.unpack('<2Q', b); fr.append(r)
            if a <= f: break
            f = a
        print("  BT " + " ".join("%#x" % x for x in fr), flush=True)
        print("  x0-3=%#x %#x %#x %#x x16=%#x" % (X[0], X[1], X[2], X[3], X[16]), flush=True)
    else:
        print("  (saved state tak ditemukan)", flush=True)
    n += 1
