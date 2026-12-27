# Apa yang sebenarnya DITERIMA proses dari getdirentries64? Pasang hbreak di entri syscall, catat uap/retval/LR, lalu hbreak sementara di LR,
# baca byte yg dikembalikan (retval = jumlah byte) dari buffer user dan urai struct direntry (d_ino@0 u64, d_seekoff@8 u64, d_reclen@16 u16,
# d_namlen@18 u16, d_type@20 u8, d_name@21). Cetak ringkasan per panggilan: jumlah entri, apakah nama cfprefsd/notifyd/distnoted/j2test terlihat.
# Alamat dikodekan keras utk kernel mt6737t_dt: _getdirentries64 = 0xfffffff007224fc0.
import gdb
gdb.execute("set pagination off")
ENTRY = 0xfffffff007224fc0
gdb.execute("hbreak *%#x" % ENTRY)
inf = gdb.selected_inferior()
def rd(a, l):
    try: return bytes(inf.read_memory(a, l))
    except Exception: return None
def u64(v): return int(v) & (2**64 - 1)
n = 0
while n < 3000:
    gdb.execute("continue")
    pc = u64(gdb.parse_and_eval("$pc"))
    if pc != ENTRY: continue
    x1 = u64(gdb.parse_and_eval("$x1")); x2 = u64(gdb.parse_and_eval("$x2")); lr = u64(gdb.parse_and_eval("$x30"))
    ub = rd(x1, 40)
    if not ub: continue
    q = [int.from_bytes(ub[i:i + 8], 'little') for i in range(0, 40, 8)]
    fd, buf, size = q[0] & 0xffffffff, q[1], q[2]
    bp = gdb.execute("hbreak *%#x" % lr, to_string=True)
    num = int(bp.split()[3])
    gdb.execute("continue")
    rv = rd(x2, 8)
    nbytes = int.from_bytes(rv, 'little', signed=True) if rv else -1
    gdb.execute("delete %d" % num)
    names = []
    if nbytes > 0:
        data = rd(buf, nbytes)
        off = 0
        while data and off + 21 <= len(data):
            reclen = int.from_bytes(data[off + 16:off + 18], 'little')
            namlen = int.from_bytes(data[off + 18:off + 20], 'little')
            if reclen < 24 or off + reclen > len(data): break
            names.append(data[off + 21:off + 21 + namlen].decode('latin1'))
            off += reclen
    com = sum(1 for s in names if s.startswith('com.apple.'))
    flags = [k for k in ('cfprefsd', 'notifyd', 'distnoted', 'j2test') if any(k in s for s in names)]
    if len(names) >= 20 or flags: print("DIR2 fd=%d size=%#x ret=%d entries=%d com.apple=%d first=%s last=%s flags=%s" % (
        fd, size, nbytes, len(names), com, names[:1], names[-1:], flags), flush=True)
    n += 1
