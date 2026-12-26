import gdb
def reg(n): return int(gdb.parse_and_eval("$"+n))&0xffffffffffffffff
def rd(a,n):
    try: return bytes(gdb.selected_inferior().read_memory(a,n))
    except Exception as e: return b'ERR'
gdb.execute("set architecture aarch64"); gdb.execute("target remote :1234")
print("PC=%#x LR=%#x"%(reg("pc"),reg("x30")),flush=True)
for r in ("x0","x1","x8","x9","x10","x11","x12","x13","x19","x20","x21","x22","x23","x24"):
    v=reg(r); s=rd(v,48) if v>0xffffff0000000000 else b''
    print(r,hex(v),repr(s.split(b'\0')[0][:48]) if s and s!=b'ERR' else '',flush=True)
# percobaan: ikuti rantai oid (x10 = oidp saat ini); cetak 12 pointer berikutnya untuk deteksi siklus
p=reg("x10"); seen=[]
for i in range(12):
    seen.append(p)
    nx=int.from_bytes(rd(p+8,8),'little') if rd(p+8,8)!=b'ERR' else 0
    print("OID",hex(p),"next",hex(nx),repr(rd(int.from_bytes(rd(p+32,8),'little') if False else 0,0)),flush=True)
    if nx==0 or nx in seen: print("CYCLE" if nx in seen else "END"); break
    p=nx
gdb.execute("detach")
