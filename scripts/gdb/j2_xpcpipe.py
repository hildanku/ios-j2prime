# Catat SEMUA pesan XPC-pipe ke/dari launchd (msgh_id 0x10000000 = permintaan, 0x20000000 = balasan) dgn kamus terurai, satu baris per pesan:
#   REQ subsystem/routine/name/flags    atau    REP error/req_pid/rec_execcnt
# Kode galat bootstrap: 1100=NOT_PRIVILEGED 1101=NAME_IN_USE 1102=UNKNOWN_SERVICE 1103=SERVICE_ACTIVE.
# Alamat kernel mt6737t_dt: _ipc_kmsg_send=0xfffffff0070c70f0. Kamus diurai oleh parser yg sama dgn j2_ipcgrep2.py.
import gdb, struct
gdb.execute("set pagination off")
gdb.execute("hbreak *0xfffffff0070c70f0")
inf = gdb.selected_inferior()
def rd(a, l):
    try: return bytes(inf.read_memory(a, l))
    except Exception: return None
def pad4(n): return (n + 3) & ~3
def parse_dict(b, o):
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
        else: v = 'type%#x' % vt
        out[key] = v
        if vt not in (0x3000, 0x4000, 0x2000, 0x9000, 0x8000, 0xd000, 0xa000, 0x0000): break
    return out
n = 0
while n < 8000:
    gdb.execute("continue")
    n += 1
    km = int(gdb.parse_and_eval("$x0")) & (2**64 - 1)
    hp = rd(km + 0x18, 8)
    if not hp: continue
    h = int.from_bytes(hp, 'little'); hd = rd(h, 32)
    if not hd: continue
    size = int.from_bytes(hd[4:8], 'little'); mid = int.from_bytes(hd[28:32], 'little')
    if mid not in (0x10000000, 0x20000000) or size > 2048 or size < 40: continue
    body = rd(h, size) or b''
    mo = body.find(b'CPX@')
    if mo < 0: continue
    try: d = parse_dict(body, mo + 8)
    except Exception as e: d = {'parse-err': str(e)}
    if mid == 0x10000000:
        print("REQ #%d sub=%s routine=%s flags=%s name=%s keys=%s" % (n, d.get('subsystem'), d.get('routine'), d.get('flags'), d.get('name'), sorted(d)[:8]), flush=True)
    else:
        print("REP #%d error=%s req_pid=%s execcnt=%s keys=%s" % (n, d.get('error'), d.get('req_pid'), d.get('rec_execcnt'), sorted(d)[:8]), flush=True)
