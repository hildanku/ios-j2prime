import gdb
gdb.execute("set pagination off")
EXEC=0xfffffff00741ef00; CI=0xfffffff0071d4100
inf=gdb.selected_inferior()
def rd(a,l):
    try: return bytes(inf.read_memory(a,l))
    except Exception: return None
def exe(x0):
    b=rd(x0,0x200)
    if not b: return "?"
    for i in range(0,len(b)-7,8):
        q=int.from_bytes(b[i:i+8],'little')
        if q>>36==0xfffffff:
            s=rd(q,100)
            if s:
                t=s.split(b'\0')[0]
                if t.startswith(b'executable_path='): return t[16:].decode()
    return "?"
gdb.execute("hbreak *%#x"%EXEC)
seen=0; n=0
while n<300:
    gdb.execute("continue")
    pc=int(gdb.parse_and_eval("$pc"))&(2**64-1)
    if pc==EXEC:
        x0=int(gdb.parse_and_eval("$x0"))&(2**64-1)
        e=exe(x0); print("EXEC",e,flush=True)
        if e.endswith("xpcproxy") and not seen:
            seen=1; gdb.execute("hbreak *%#x"%CI)
    else:
        x0=int(gdb.parse_and_eval("$x0"))&(2**64-1)
        b=rd(x0,120); s=b.split(b'\0')[0].decode('latin1') if b else "?"
        print("PATH",s,flush=True); n+=1
