# Diagnosa /dev/oslog LOGBUFFERMAP (logd: "BUG IN LIBDISPATCH: Unexpected kernel buffer size"). Cetak: ioctl com, isi kernel_firehose_addr,
# kode kembali mach_make_memory_entry_64 dan nilai map_info yg dikembalikan. Alamat utk kernel mt6737t_exit (cari ulang: scripts/kdis.py KERNEL --sym NAMA).
import gdb, struct
gdb.execute("set pagination off")
IOC = 0xfffffff00745bea0; MME = 0xfffffff0071a4a80
import os
KFA = int(os.environ.get('J2KFA', '0'), 16)
gdb.execute("hbreak *%#x" % IOC); gdb.execute("hbreak *%#x" % MME)
inf = gdb.selected_inferior()
def u(r): return int(gdb.parse_and_eval(r)) & (2**64 - 1)
def rd(a, l):
    try: return bytes(inf.read_memory(a, l))
    except Exception: return None
state = None; n = 0
while n < 40:
    gdb.execute("continue"); n += 1
    pc = u("$pc")
    if pc == IOC:
        com = u("$x1"); data = u("$x2"); lr = u("$x30")
        kfa = struct.unpack('<Q', rd(KFA, 8))[0] if KFA and rd(KFA, 8) else None
        print("oslogioctl com=%#x data=%#x kernel_firehose_addr=%s" % (com, data, hex(kfa) if kfa is not None else None), flush=True)
        if com == 0x4010744f:
            state = ('ioc', data)
            gdb.execute("hbreak *%#x" % lr)   # kembali ke ioctl dispatcher: baca data setelahnya
            ret_ioc = lr
    elif pc == MME and state:
        lr = u("$x30"); size_p = u("$x1"); off = u("$x2"); flags = u("$x3")
        sz = rd(size_p, 8)
        print("  make_memory_entry_64 size=%s off=%#x flags=%#x lr=%#x" % (hex(struct.unpack('<Q', sz)[0]) if sz else None, off, flags, lr), flush=True)
        gdb.execute("hbreak *%#x" % lr)
        state = ('mme', lr, state[1])
    elif state and state[0] == 'mme' and pc == state[1]:
        print("  -> kr=%d (%#x)" % (u("$x0") & 0xffffffff, u("$x0") & 0xffffffff), flush=True)
        state = ('ioc', state[2])
    elif state and state[0] == 'ioc' and pc == ret_ioc:
        d = rd(state[1], 16)
        print("  data setelah ioctl: %s" % (d.hex() if d else None), flush=True)
        state = None
