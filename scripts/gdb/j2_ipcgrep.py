# Cari pesan Mach (ipc_kmsg_send) yang isinya memuat salah satu kata kunci (mis. nama layanan 'cfprefsd'). Argumen kmsg = x0;
# ikm_header = *(kmsg+0x18); mach_msg_header_t {bits u32, size u32, remote u64, local u64, voucher u32, id u32}; isi XPC memuat string ASCII.
# Alamat dikodekan keras utk kernel mt6737t_dt: _ipc_kmsg_send = 0xfffffff0070c70f0 (cari ulang: scripts/kdis.py KERNEL --sym ipc_kmsg_send).
import gdb, re, os
KEYS = [k.encode() for k in os.environ.get('J2KEYS', 'cfprefsd,system.logger').split(',')]
gdb.execute("set pagination off")
gdb.execute("hbreak *0xfffffff0070c70f0")
inf = gdb.selected_inferior()
def rd(a, l):
    try: return bytes(inf.read_memory(a, l))
    except Exception: return None
n = 0; hits = {k: 0 for k in KEYS}
while n < 6000:
    gdb.execute("continue")
    n += 1
    km = int(gdb.parse_and_eval("$x0")) & (2**64 - 1)
    hp = rd(km + 0x18, 8)
    if not hp: continue
    h = int.from_bytes(hp, 'little')
    hd = rd(h, 32)
    if not hd: continue
    size = int.from_bytes(hd[4:8], 'little'); mid = int.from_bytes(hd[28:32], 'little')
    if size > 4096 or size < 24: continue
    body = rd(h, size) or b''
    for k in KEYS:
        if k in body:
            hits[k] += 1
            strs = [s.decode('latin1') for s in re.findall(rb'[\x20-\x7e]{4,}', body)][:14]
            print("MSG #%d id=%#x size=%d key=%s strs=%s" % (n, mid, size, k.decode(), strs), flush=True)
    if n % 300 == 0: print("PROGRESS", n, hits, flush=True)
