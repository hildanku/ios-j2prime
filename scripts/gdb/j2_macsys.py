import gdb
gdb.execute("set pagination off")
EXEC=0xfffffff00741ef00; MS=0xfffffff0075e8560; EX=0xfffffff0074291c0
inf=gdb.selected_inferior()
def rd(a,l):
    try: return bytes(inf.read_memory(a,l))
    except Exception: return None
def u(r): return int(gdb.parse_and_eval(r))&(2**64-1)
gdb.execute("hbreak *%#x"%MS); gdb.execute("hbreak *%#x"%EX)
n=0
while n<30:
    gdb.execute("continue"); pc=u("$pc")
    if pc==EX: print("EXIT1 rv=%#x"%u("$x1"),flush=True); n+=1; continue
    uap=u("$x1"); b=rd(uap,24)
    t=int.from_bytes(b[0:8],'little'); call=int.from_bytes(b[8:12],'little')
    s=rd(t,32); s=s.split(b'\0')[0].decode('latin1') if s else '?'
    lr=u("$x30"); gdb.execute("tbreak *%#x"%lr); gdb.execute("continue")
    print("MAC",s,call,"ret x0=%#x"%u("$x0"),flush=True)
