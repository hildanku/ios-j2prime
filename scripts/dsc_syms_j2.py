import struct,sys,bisect,pickle,os
P='/home/svega/ipsw-j2-iphone6-1/stage2/System/Library/Caches/com.apple.dyld/dyld_shared_cache_arm64'
cache='/tmp/gd/dsc_syms.pkl'
if not os.path.exists(cache):
    f=open(P,'rb'); h=f.read(0x100)
    loc,locsz=struct.unpack_from('<QQ',h,0x48)
    f.seek(loc); hdr=f.read(24)
    nlo,nlc,sto,sts,eo,ec=struct.unpack('<6I',hdr)
    f.seek(loc+nlo); nl=f.read(nlc*16)
    f.seek(loc+sto); st=f.read(sts)
    f.seek(loc+eo); ents=[struct.unpack('<III',f.read(12)) for _ in range(ec)]
    mo,mc,io,ic=struct.unpack_from('<IIII',h,16)
    f.seek(io); imgs=[struct.unpack('<QQQII',f.read(32)) for _ in range(ic)]
    paths=[]
    for a,mt,ino,po,pad in imgs:
        f.seek(po); paths.append(f.read(200).split(b'\0')[0].decode())
    syms=[]
    for do,si,sc in ents:
        # dylibOffset = offset of mach header from cache start -> image
        for k in range(sc):
            n_strx,n_type,n_sect,n_desc,n_value=struct.unpack_from('<IBBHQ',nl,(si+k)*16)
            name=st[n_strx:st.index(b'\0',n_strx)].decode('latin1')
            syms.append((n_value,name,do))
    syms.sort()
    pickle.dump((syms,[(i[0],p) for i,p in zip(imgs,paths)]),open(cache,'wb'))
syms,imgs=pickle.load(open(cache,'rb'))
print(len(syms),"simbol")
if len(sys.argv)>1 and sys.argv[1]=='find':
    for v,n,d in syms:
        if n in sys.argv[2:]: print(hex(v),n)
