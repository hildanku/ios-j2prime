import gdb
def reg(n): return int(gdb.parse_and_eval("$"+n))&0xffffffffffffffff
def u32(a): return int.from_bytes(bytes(gdb.selected_inferior().read_memory(a,4)),'little')
def u64(a): return int.from_bytes(bytes(gdb.selected_inferior().read_memory(a,8)),'little')
gdb.execute("set architecture aarch64"); gdb.execute("target remote :1234"); gdb.execute("set pagination off")
for a in (0xfffffff0074360b0,0xfffffff0074369c0): gdb.execute("hbreak *%#x"%a)
for k in range(60):
    gdb.execute("continue", to_string=True)
    pc=reg("pc"); uap=reg("x1"); lr=reg("x30")
    name='csops' if pc==0xfffffff0074360b0 else 'csops_audittoken'
    pid=u32(uap); ops=u32(uap+8); usize=u64(uap+24)
    gdb.execute("hbreak *%#x"%lr); gdb.execute("continue", to_string=True)
    r=reg("x0")&0xffffffff
    gdb.execute("delete"); 
    for a in (0xfffffff0074360b0,0xfffffff0074369c0): gdb.execute("hbreak *%#x"%a)
    print("%s pid=%d ops=%d usize=%d ret=%d"%(name,pid,ops,usize,r if r<0x80000000 else r-(1<<32)),flush=True)
gdb.execute("kill")
