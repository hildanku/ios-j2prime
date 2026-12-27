# Apa yang DITERIMA proses dari getattrlistbulk (dipakai launchd?). hbreak di entri syscall (uap=x1: dirfd int@0, alist@8, attributeBuffer@16,
# bufferSize@24, options@32), hbreak sementara di LR utk membaca retval (*x2 = jumlah entri) lalu urai buffer: tiap entri
# [u32 length][attribute_set_t 20 byte bila ATTR_CMN_RETURNED_ATTRS][attrreference name{i32 off rel, u32 len}]...
# Alamat dikodekan keras utk kernel mt6737t_dt: _getattrlistbulk = 0xfffffff0071eff50.
import gdb
gdb.execute("set pagination off")
ENTRY = 0xfffffff0071eff50
gdb.execute("hbreak *%#x" % ENTRY)
inf = gdb.selected_inferior()
def rd(a, l):
    try: return bytes(inf.read_memory(a, l))
    except Exception: return None
def u64(v): return int(v) & (2**64 - 1)
n = 0
while n < 400:
    gdb.execute("continue")
    if u64(gdb.parse_and_eval("$pc")) != ENTRY: continue
    x1 = u64(gdb.parse_and_eval("$x1")); x2 = u64(gdb.parse_and_eval("$x2")); lr = u64(gdb.parse_and_eval("$x30"))
    ub = rd(x1, 40)
    if not ub: continue
    q = [int.from_bytes(ub[i:i + 8], 'little') for i in range(0, 40, 8)]
    fd, alist, abuf, bsize, opts = q[0] & 0xffffffff, q[1], q[2], q[3], q[4]
    al = rd(alist, 24) or b'\0' * 24
    common = int.from_bytes(al[4:8], 'little'); fileattr = int.from_bytes(al[16:20], 'little')
    bp = gdb.execute("hbreak *%#x" % lr, to_string=True); num = int(bp.split()[3])
    gdb.execute("continue")
    rv = rd(x2, 8); cnt = int.from_bytes(rv, 'little', signed=True) if rv else -1
    gdb.execute("delete %d" % num)
    names = []
    if cnt > 0:
        data = rd(abuf, min(bsize, 0x8000)) or b''
        off = 0
        for _ in range(cnt):
            if off + 4 > len(data): break
            ln = int.from_bytes(data[off:off + 4], 'little')
            if ln < 8 or off + ln > len(data): break
            pos = off + 4
            if common & 0x80000000: pos += 20
            if common & 0x20000000: pos += 4
            if common & 1 and pos + 8 <= len(data):
                o = int.from_bytes(data[pos:pos + 4], 'little', signed=True)
                l = int.from_bytes(data[pos + 4:pos + 8], 'little')
                s = pos + o
                if 0 <= s < len(data): names.append(data[s:s + max(l - 1, 0)].decode('latin1'))
            off += ln
    flags = [k for k in ('cfprefsd', 'notifyd', 'distnoted', 'j2test') if any(k in s for s in names)]
    print("BULK fd=%d bsize=%#x opts=%#x common=%#x file=%#x ret=%d names=%d first=%s last=%s flags=%s" % (
        fd, bsize, opts, common, fileattr, cnt, len(names), names[:2], names[-1:], flags), flush=True)
    n += 1
