# Seperti j2_ipcgrep.py, tapi mengurai kamus XPC di badan pesan (magic '@XPC' di offset 32 dari header kernel) dan, utk tiap pesan yg memuat
# kata kunci (J2KEYS), mencetak kamusnya + N pesan berikutnya (kemungkinan balasan launchd). Alamat kernel mt6737t_dt: _ipc_kmsg_send=0xfffffff0070c70f0.
import gdb, re, os, struct
KEYS = [k.encode() for k in os.environ.get('J2KEYS', 'cfprefsd').split(',')]
AFTER = int(os.environ.get('J2AFTER', '4')); MAXDUMP = int(os.environ.get('J2MAXDUMP', '12'))
gdb.execute("set pagination off")
gdb.execute("hbreak *0xfffffff0070c70f0")
inf = gdb.selected_inferior()
def rd(a, l):
    try: return bytes(inf.read_memory(a, l))
    except Exception: return None
def pad4(n): return (n + 3) & ~3
def parse_dict(b, o, depth=0):
    # b[o:] = type(4) size(4) count(4) lalu entri (key\0 pad4, type(4), nilai)
    t, size, cnt = struct.unpack_from('<III', b, o); o += 12
    out = {}
    for _ in range(min(cnt, 40)):
        e = b.index(b'\0', o); key = b[o:e].decode('latin1'); o = pad4(e + 1)
        vt = struct.unpack_from('<I', b, o)[0]; o += 4
        if vt == 0x3000: v = struct.unpack_from('<q', b, o)[0]; o += 8
        elif vt == 0x4000: v = struct.unpack_from('<Q', b, o)[0]; o += 8
        elif vt == 0x2000: v = struct.unpack_from('<I', b, o)[0]; o += 4
        elif vt == 0x9000:
            l = struct.unpack_from('<I', b, o)[0]; v = b[o + 4:o + 4 + l - 1].decode('latin1'); o += 4 + pad4(l)
        elif vt == 0x8000:
            l = struct.unpack_from('<I', b, o)[0]; v = 'data[%d]' % l; o += 4 + pad4(l)
        elif vt in (0xd000, 0x1000, 0x5000, 0x6000, 0x7000, 0xa000, 0xb000, 0xc000, 0xe000, 0x0000): v = 'type%#x' % vt
        elif vt == 0xf000 and depth < 2: v = parse_dict(b, o, depth + 1); break
        else: v = 'type%#x?' % vt; break
        out[key] = v
    return out
def show(km, tag, n):
    hp = rd(km + 0x18, 8)
    if not hp: return None
    h = int.from_bytes(hp, 'little'); hd = rd(h, 32)
    if not hd: return None
    size = int.from_bytes(hd[4:8], 'little'); mid = int.from_bytes(hd[28:32], 'little')
    if size > 4096 or size < 24: return None
    body = rd(h, size) or b''
    d = None
    mo = body.find(b'CPX@')
    if mo >= 0:
        try: d = parse_dict(body, mo + 8)
        except Exception as e: d = 'parse-err %s | hex=%s' % (e, body[mo:mo + 96].hex())
    return body, size, mid, d
n = 0; after = 0; dumped = 0
while n < 8000:
    gdb.execute("continue")
    n += 1
    km = int(gdb.parse_and_eval("$x0")) & (2**64 - 1)
    r = show(km, '', n)
    if not r: continue
    body, size, mid, d = r
    hit = [k.decode() for k in KEYS if k in body]
    if hit and dumped < MAXDUMP:
        print("REQ #%d id=%#x size=%d key=%s dict=%s" % (n, mid, size, hit, d), flush=True); dumped += 1; after = AFTER
    elif after > 0:
        print("  NEXT #%d id=%#x size=%d dict=%s" % (n, mid, size, d if d is not None else re.findall(rb'[\x20-\x7e]{4,}', body)[:6]), flush=True); after -= 1
    if n % 400 == 0: print("PROGRESS", n, flush=True)
