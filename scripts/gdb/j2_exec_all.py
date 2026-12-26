import gdb
gdb.execute("set pagination off")
gdb.execute("hbreak *0xfffffff00741f000")
inf=gdb.selected_inferior()
n=0
def rd(a,l):
    try: return bytes(inf.read_memory(a,l))
    except Exception: return None
def cstr(a):
    b=rd(a,160)
    if not b: return None
    s=b.split(b'\0')[0]
    return s.decode('latin1') if len(s)>3 and all(32<=c<127 for c in s) else None
while n<1200:
    gdb.execute("continue")
    x0=int(gdb.parse_and_eval("$x0"))&(2**64-1)
    b=rd(x0,0x200)
    out=[]; pass
    if b:
        for i in range(0,len(b)-7,8):
            q=int.from_bytes(b[i:i+8],'little')
            if q>>36==0xfffffff or (q>>40)==0xff:
                s=cstr(q)
                if s: out.append((i,s))
    if not any("xpcproxy" in o[1] for o in out): print("EXEC", out[:1], flush=True)
    n+=1
