# lacak exception_triage_thread: cetak tipe/kode, dan (heuristik) saved state user (pc, lr, sp, far, esr, x0..x3).
# alamat dikodekan keras untuk build 51955522868 (mt6737t_sbx.unstripped); cari ulang dgn kdis.py --sym exception_triage_thread
import gdb,struct
gdb.execute("set pagination off")
ET=0xfffffff0070e4080
inf=gdb.selected_inferior(); M=2**64-1
def u(r): return int(gdb.parse_and_eval(r))&M
def rd(a,l):
    try: return bytes(inf.read_memory(a,l))
    except Exception: return None
gdb.execute("hbreak *%#x"%ET)
n=0
while n<4:
    gdb.execute("continue")
    exc=u("$x0"); cp=u("$x1"); cnt=u("$x2"); th=u("$x3")
    _c=rd(cp,16)
    if exc!=1 or not _c or struct.unpack('<2Q',_c)[0]!=2: continue
    codes=rd(cp,16); c=struct.unpack('<2Q',codes) if codes else (None,None)
    found=None
    tb=rd(th,0x800)
    if tb:
        for off in range(0,0x800-8,8):
            p=struct.unpack_from('<Q',tb,off)[0]
            if p>>36!=0xfffffff: continue
            s=rd(p,0x130)
            if not s: continue
            hdr=struct.unpack_from('<2I',s,0)
            pc=struct.unpack_from('<Q',s,264)[0]; cpsr=struct.unpack_from('<I',s,272)[0]
            if 40<hdr[1]<120 and (cpsr&0xf)==0 and 0x100000000<=pc<0x400000000:
                found=(off,p,s); break
    print("EXC type=%d code0=%#x code1=%#x cnt=%d"%(exc,c[0] or 0,c[1] or 0,cnt),flush=True)
    if found:
        off,p,s=found
        X=struct.unpack_from('<34Q',s,8)
        far=struct.unpack_from('<Q',s,280)[0]; esr=struct.unpack_from('<I',s,288)[0]
        for nm,a in (("pc",X[32]),("lr",X[30])):
            b=rd(a-0x20,0x40); print("  MEM %s %#x %s"%(nm,a,b.hex() if b else None),flush=True)
        fr=[X[32],X[30]]; f=X[29]
        for _ in range(20000):
            b=rd(f,16)
            if not b or f==0: break
            a,r=struct.unpack('<2Q',b); fr.append(r)
            if a<=f: break
            f=a
        import collections
        cc=collections.Counter(fr[2:])
        print("  DEPTH",len(fr),"unik",len(cc),"top",[(hex(a),c) for a,c in cc.most_common(8)],flush=True)
        print("  BT "+" ".join("%#x"%x for x in fr[:30]),flush=True)
        print("  upcb@thread+%#x pc=%#x lr=%#x sp=%#x fp=%#x far=%#x esr=%#x x0-3=%#x %#x %#x %#x"%(off,X[32],X[30],X[31],X[29],far,esr,X[0],X[1],X[2],X[3]),flush=True)
    else: print("  upcb tak ditemukan",flush=True)
    n+=1
