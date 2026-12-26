import gdb
SYSENT=0xfffffff00709c7f0
gdb.execute("set architecture aarch64"); gdb.execute("target remote :1234"); gdb.execute("set pagination off")
labels={0xfffffff007513430:'create_threadstack',0xfffffff0075136f0:'setup_thread',0xfffffff0073e9ae0:'add_new_idle_thread',0xfffffff0073e8f40:'schedule_creator',0xfffffff0071de994:'SYSCALL'}
for a in labels: gdb.execute("hbreak *%#x"%a)
ev=[]
for i in range(8000):
    gdb.execute("continue", to_string=True)
    pc=int(gdb.parse_and_eval("$pc"))&0xffffffffffffffff
    l=labels.get(pc,'?')
    if l=='SYSCALL':
        x22=int(gdb.parse_and_eval("$x22"))&0xffffffffffffffff
        n=(x22-SYSENT)//24
        ev.append('sys%d'%n)
        if n==1: break
    else: ev.append(l)
print("EVENTS", ' '.join(ev[-60:]), flush=True)
print("NONSYS", [e for e in ev if not e.startswith('sys')], flush=True)
gdb.execute("kill")
