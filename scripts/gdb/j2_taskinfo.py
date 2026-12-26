import gdb
gdb.execute("set pagination off")
EXEC=0xfffffff00741ef00; TI=int(open('/tmp/gd/ti.addr').read(),16)
def u(r): return int(gdb.parse_and_eval(r))&(2**64-1)
gdb.execute("hbreak *%#x"%EXEC); 
armed=False; n=0
while n<60:
    gdb.execute("continue"); pc=u("$pc")
    if pc==EXEC:
        if not armed: gdb.execute("hbreak *%#x"%TI); armed=True
        print("EXEC",flush=True); continue
    fl=u("$x1"); lr=u("$x30"); gdb.execute("tbreak *%#x"%lr); gdb.execute("continue")
    print("TASK_INFO flavor",fl,"ret",hex(u("$x0")),flush=True); n+=1
