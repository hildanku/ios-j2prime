# Lacak syscall pembacaan direktori oleh launchd (pid 1): getattrlistbulk / getdirentries64 / getdirentries / getdirentriesattr.
# Cetak argumen mentah (uap = x1): untuk getdirentries64 qword[0]=fd (rendah), [1]=buf, [2]=bufsize, [3]=basep.
# Alamat dikodekan keras utk kernel mt6737t_dt (cari ulang: scripts/kdis.py KERNEL --sym NAMA). pid = *(u32*)(proc+0x10).
import gdb
gdb.execute("set pagination off")
F = {0xfffffff0071eff50: "getattrlistbulk", 0xfffffff007224fc0: "getdirentries64",
     0xfffffff007224bb0: "getdirentries", 0xfffffff0072255f0: "getdirentriesattr"}
for a in F: gdb.execute("hbreak *%#x" % a)
inf = gdb.selected_inferior()
def rd(a, l):
    try: return bytes(inf.read_memory(a, l))
    except Exception: return None
n = 0
while n < 400:
    gdb.execute("continue")
    pc = int(gdb.parse_and_eval("$pc")) & (2**64 - 1)
    x0 = int(gdb.parse_and_eval("$x0")) & (2**64 - 1)
    x1 = int(gdb.parse_and_eval("$x1")) & (2**64 - 1)
    pb = rd(x0 + 0x10, 4); pid = int.from_bytes(pb, 'little') if pb else -1
    ub = rd(x1, 40)
    q = [int.from_bytes(ub[i:i + 8], 'little') for i in range(0, 40, 8)] if ub else []
    print("DIR pid=%d %s args=%s" % (pid, F.get(pc, hex(pc)), [hex(v) for v in q]), flush=True)
    n += 1
