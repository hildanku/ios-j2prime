# Jejak exec lengkap: path + argv (termasuk xpcproxy <label>). Offset image_params (xnu-4903, bsd/sys/imgact.h):
#   ip_argc @0x4c (int), ip_startargv @0x58 (char*), ip_strings @0x70.
# hbreak di load_machfile (x0 = imgp; argv sudah diekstrak: exec_extract_strings dipanggil sebelum load_machfile, kern_exec.c:924 vs 977; di entry exec_mach_imgact argc masih 0).
# Alamat dikodekan keras per kernel (vmd: load_machfile = 0xfffffff0074a2590; cari ulang dgn scripts/kdis.py --sym _load_machfile).
import gdb
gdb.execute("set pagination off")
gdb.execute("hbreak *0xfffffff0074a2590")
inf = gdb.selected_inferior()
def rd(a, l):
    try: return bytes(inf.read_memory(a, l))
    except Exception: return None
n = 0
while n < 1500:
    gdb.execute("continue")
    x0 = int(gdb.parse_and_eval("$x0")) & (2**64 - 1)
    h = rd(x0, 0x80)
    if not h:
        print("EXEC ?", flush=True); n += 1; continue
    argc = int.from_bytes(h[0x4c:0x50], 'little')
    sa = int.from_bytes(h[0x58:0x60], 'little')
    st = int.from_bytes(h[0x70:0x78], 'little')
    argv = []
    b = rd(sa, 0x300) if sa else None
    if b:
        argv = [p.decode('latin1') for p in b.split(b'\0')[:max(argc, 1)]]
    sb = rd(st, 0x100) if st else b''
    path = (sb or b'').split(b'\0')[0].decode('latin1')
    print("EXEC argc=%d argv=%r strings0=%r" % (argc, argv, path), flush=True)
    n += 1
