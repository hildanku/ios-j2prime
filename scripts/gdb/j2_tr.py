import gdb, json, collections
names={int(k):v for k,v in json.load(open('/tmp/x-gdb-m/sysnames.json')).items()}
names.update({97:'socket',368:'workq_kernreturn',367:'workq_open',366:'bsdthread_register',423:'semwait_signal_nocancel',360:'bsdthread_create',361:'bsdthread_terminate',373:'?373',375:'kevent_id',374:'kevent_qos'})
SYSENT=0xfffffff00709c7f0; BLR=0xfffffff0071de984
def reg(n): return int(gdb.parse_and_eval("$"+n))&0xffffffffffffffff
def rd(a,n):
    try: return bytes(gdb.selected_inferior().read_memory(a,n))
    except Exception: return b''
gdb.execute("set architecture aarch64"); gdb.execute("target remote :1234"); gdb.execute("set pagination off")
gdb.execute("hbreak *%#x"%BLR)
log=[]
for i in range(4000):
    gdb.execute("continue", to_string=True)
    n=(reg("x22")-SYSENT)//24
    uap=reg("x1")
    w=[int.from_bytes(rd(uap+8*k,8) or b'\0'*8,'little') for k in range(3)]
    log.append((n,w))
print("TOTAL",len(log),"COUNTS",collections.Counter(n for n,_ in log).most_common(12),flush=True)
for n,w in log[-50:]:
    s=''
    if n in (5,338,340,189,190,274,220,398):
        p=rd(w[0],80).split(b'\0')[0]; s=repr(p[:60])
    print("SYS %3d %-24s %s %s"%(n,names.get(n,'?'),' '.join('%#x'%x for x in w),s),flush=True)
gdb.execute("kill")
