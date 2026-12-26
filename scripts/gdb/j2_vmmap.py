# pada EXC_BAD_ACCESS code0=2 (protection failure): cari vm_map thread (heuristik: links.start kecil, links.end=0xfc0000000), cetak entri di sekitar far.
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
    exc=u("$x0"); cp=u("$x1"); th=u("$x3")
    c=struct.unpack('<2Q',rd(cp,16))
    if exc!=1 or c[0]!=2: continue
    far=c[1]; tb=rd(th,0x1800); mp=None
    def probe(p):
        s=rd(p,0x80)
        if not s: return None
        for k in range(0,0x80-32,8):
            pv,nx,st,en=struct.unpack_from('<4Q',s,k)
            if en==0xfc0000000 and 0x100000000<=st<0x120000000 and nx>>36==0xfffffff and pv>>36==0xfffffff: return p+k
        return None
    for off in range(0,0x1800-8,8):
        p=struct.unpack_from('<Q',tb,off)[0]
        if p>>36!=0xfffffff: continue
        r=probe(p)
        if r: mp=(off,r); break
    if not mp:
        for off in range(0,0x1800-8,8):
            p=struct.unpack_from('<Q',tb,off)[0]
            if p>>36!=0xfffffff: continue
            sb=rd(p,0x400)
            if not sb: continue
            for o2 in range(0,0x400-8,8):
                q=struct.unpack_from('<Q',sb,o2)[0]
                if q>>36!=0xfffffff or q==p: continue
                r=probe(q)
                if r: mp=((off,o2),r); break
            if mp: break
    print("FAULT far=%#x map=%s"%(far,mp),flush=True)
    if not mp: n+=1; continue
    e=struct.unpack('<Q',rd(mp[1]+8,8))[0]; cnt=0; ents=[]
    while cnt<4000:
        s=rd(e,0x60)
        if not s: break
        pv,nx,st,en=struct.unpack_from('<4Q',s,0)
        ents.append((e,st,en,s[32:96].hex()))
        if nx==mp[1] or nx==0: break
        e=nx; cnt+=1
    print("  entri total",len(ents),flush=True)
    for i,(e,st,en,raw) in enumerate(ents):
        if st<=far<en or (i+1<len(ents) and ents[i+1][1]<=far<ents[i+1][2]) or (i>0 and ents[i-1][1]<=far<ents[i-1][2]):
            print("  ENT %#x %#x-%#x raw=%s"%(e,st,en,raw),flush=True)
        if st>=0x16e000000 and st<=0x170000000 and not (st<=far<en): print("  near %#x-%#x raw=%s"%(st,en,raw[:48]),flush=True)
    n+=1
