import gdb
def reg(n): return int(gdb.parse_and_eval("$"+n))&0xffffffffffffffff
gdb.execute("set architecture aarch64"); gdb.execute("target remote :1234"); gdb.execute("set pagination off")
FUN={0xfffffff0074a4000:'load_code_signature',0xfffffff007473390:'ubc_cs_blob_add',0xfffffff007472ef0:'cs_validate_csblob',0xfffffff0075ed110:'mac_vnode_check_signature'}
def arm():
    for a in FUN: gdb.execute("hbreak *%#x"%a)
arm()
seen=0
for k in range(60):
    gdb.execute("continue", to_string=True)
    pc=reg("pc"); name=FUN[pc]; lr=reg("x30")
    gdb.execute("delete"); gdb.execute("hbreak *%#x"%lr); gdb.execute("continue", to_string=True)
    r=reg("x0")&0xffffffff; r=r if r<0x80000000 else r-(1<<32)
    print("%s -> %d"%(name,r),flush=True)
    gdb.execute("delete"); arm()
gdb.execute("kill")
