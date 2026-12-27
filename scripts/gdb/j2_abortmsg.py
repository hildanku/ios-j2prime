# Break di libc++abi `abort_message` (simbol lokal dyld cache; alamat = 0x180088704 + slide cache). Slide cache TIDAK tetap antar-boot di kernel ini?
# Pada build 52070233704 slide = 0x4a6ec000 (diturunkan dari rantai BT). Env J2SLIDE utk menimpa.
# Cetak format + argumen string (mis. "terminating with uncaught exception of type %s: %s") dan backtrace (lr + rantai fp).
import gdb, struct, os, re
SLIDE = int(os.environ.get('J2SLIDE', '0x4a6ec000'), 16)
BASE = int(os.environ.get('J2BASE', '0x180088704'), 16)   # abort_message
MAXN = int(os.environ.get('J2N', '14'))
gdb.execute("set pagination off"); gdb.execute("hbreak *%#x" % (BASE + SLIDE))
inf = gdb.selected_inferior(); M = 2**64 - 1
def u(r): return int(gdb.parse_and_eval(r)) & M
def rd(a, l):
    try: return bytes(inf.read_memory(a, l))
    except Exception: return None
def cstr(a, n=200):
    if not (0x100000 < a < 0x3_0000_0000): return None
    b = rd(a, n)
    if not b: return None
    s = b.split(b'\0')[0]
    return s.decode('latin1') if len(s) >= 2 and all(32 <= c < 127 or c in (9, 10) for c in s) else None
n = 0
while n < MAXN:
    gdb.execute("continue")
    x = [u("$x%d" % i) for i in range(6)]
    lr = u("$x30"); fp = u("$x29")
    fr = [lr]; f = fp
    for _ in range(14):
        b = rd(f, 16)
        if not b or f == 0: break
        a, r = struct.unpack('<2Q', b); fr.append(r)
        if a <= f: break
        f = a
    print("ABORT_MSG fmt=%r a1=%r a2=%r a3=%r" % (cstr(x[0]), cstr(x[1]), cstr(x[2]), cstr(x[3])), flush=True)
    print("  BT " + " ".join("%#x" % v for v in fr), flush=True)
    n += 1
