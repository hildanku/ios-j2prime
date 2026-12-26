import gdb, json
names={int(k):v for k,v in json.load(open('/tmp/x-gdb-m/sysnames.json')).items()}
names.update({97:'socket',368:'workq_kernreturn',367:'workq_open',331:'?331',423:'__semwait_signal_nocancel'})
SYSENT=0xfffffff00709c7f0
def rdmem(a,n): return bytes(gdb.selected_inferior().read_memory(a,n))
def u64(a): return int.from_bytes(rdmem(a,8),'little')
gdb.execute("set architecture aarch64"); gdb.execute("target remote :1234"); gdb.execute("set pagination off")
gdb.execute("hbreak *0xfffffff0071de994")
gdb.execute("hbreak *0xfffffff0071de998")
log=[]; cur=None
for i in range(12000):
    gdb.execute("continue", to_string=True)
    pc=int(gdb.parse_and_eval("$pc"))&0xffffffffffffffff
    if pc==0xfffffff0071de994:
        x22=int(gdb.parse_and_eval("$x22"))&0xffffffffffffffff
        uap=int(gdb.parse_and_eval("$x1"))&0xffffffffffffffff
        n=(x22-SYSENT)//24
        try: w=[u64(uap+8*k) for k in range(3)]
        except Exception: w=[]
        cur=[n,w,None]; log.append(cur)
        if n==1: break
    else:
        if cur is not None: cur[2]=int(gdb.parse_and_eval("$x0"))&0xffffffff
print("TOTAL",len(log),flush=True)
for n,w,r in log[-30:]:
    print("SYS %3d %-22s %s -> %s"%(n,names.get(n,'?'),' '.join('%#x'%x for x in w), ('%d'%(r if r<0x80000000 else r-(1<<32))) if r is not None else '-'),flush=True)
gdb.execute("kill")
