import gdb,struct
gdb.execute("set pagination off")
SLEH=0xfffffff0071ddf40
inf=gdb.selected_inferior()
M=2**64-1
def u(r): return int(gdb.parse_and_eval(r))&M
def rd(a,l):
    try: return bytes(inf.read_memory(a,l))
    except Exception: return None
def q(a):
    b=rd(a,8); return struct.unpack('<Q',b)[0] if b else None
def cs(a):
    if a is None or a<0x1000: return None
    b=rd(a,100)
    return b.split(b'\0')[0].decode('latin1') if b else None
gdb.execute("hbreak *%#x"%SLEH)
base=None
for it in range(400000):
    gdb.execute("continue")
    ctx=u("$x0"); esr=u("$x1")
    if (esr>>26)!=0x15: continue
    st=rd(ctx,280)
    if not st: continue
    X=struct.unpack_from('<34Q',st,8)  # x0..x28, fp, lr, sp? approx
    if X[16]!=381 or X[1]!=4: continue
    if cs(X[0])!="Sandbox": continue
    fp=X[29]; lr=X[30]; print("SANDBOX4 fp=%#x lr=%#x"%(fp,lr),flush=True)
    rets=[lr]; f=fp
    for i in range(10):
        a=q(f); r=q(f+8) if a else None
        if r is None: break
        rets.append(r); f=a
        if a==0: break
    print("RETS",[hex(r) for r in rets],flush=True)
    for r in rets:
        if 0x100000000<=r<0x140000000:
            p=(r&~0x3fff)
            for k in range(0,64):
                b=rd(p-k*0x4000,4)
                if b==b'\xcf\xfa\xed\xfe': base=p-k*0x4000; break
            if base: break
    print("BASE",hex(base) if base else None,flush=True)
    break
gdb.execute("delete")
XP=open('/home/svega/ipsw-j2-iphone6-1/stage2/usr/libexec/xpcproxy','rb').read()
if base:
    for off in (0x580c,0x5800,0x4b24,0x6080,0x4cb8):
        gdb.execute("hbreak *%#x"%(base+off))
    cnt=0
    while cnt<6:
        gdb.execute("continue")
        pc=u("$pc")-base
        if rd(base+pc,4)!=XP[pc:pc+4] or rd(base,4)!=b'\xcf\xfa\xed\xfe': continue
        cnt+=1
        print("HIT off=%#x x0=%#x x1=%#x x2=%#x x3=%#x x21=%#x x22=%#x x23=%#x lr=%#x"%(pc,u("$x0"),u("$x1"),u("$x2"),u("$x3"),u("$x21"),u("$x22"),u("$x23"),u("$x30")),flush=True)
        print("  x22 str:",cs(u("$x22")),flush=True)
        a=u("$x21")
        for j in range(-2,16):
            v=q(a+8*j); print("  [x21%+d]=%s %r"%(j,hex(v) if v is not None else None, cs(v)),flush=True)
