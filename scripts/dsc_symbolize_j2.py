import re,mmap,bisect,pickle,collections
P='/home/svega/ipsw-j2-iphone6-1/stage2/System/Library/Caches/com.apple.dyld/dyld_shared_cache_arm64'
f=open(P,'rb'); mm=mmap.mmap(f.fileno(),0,access=mmap.ACCESS_READ)
syms,imgs=pickle.load(open('/tmp/gd/dsc_syms.pkl','rb'))
keys=[s[0] for s in syms]; ia=sorted(imgs); ik=[i[0] for i in ia]
def img(a):
    k=bisect.bisect_right(ik,a)-1; return ia[k][1].split('/')[-1],a-ia[k][0]
def sym(a):
    k=bisect.bisect_right(keys,a)-1; return "%s+%#x"%(syms[k][1],a-syms[k][0])
slide=None
lines=open('/tmp/gd/crash2.out').read().splitlines()
for l in lines:
    m=re.match(r'  MEM pc (0x[0-9a-f]+) ([0-9a-f]+)',l)
    if m and slide is None:
        a=int(m.group(1),16); off=mm.find(bytes.fromhex(m.group(2))[:0x30])
        if off>=0: slide=a-(0x180000000+off+0x20); print("slide",hex(slide))
def S(a):
    u=a-slide
    if 0x180000000<=u<0x280000000:
        n,o=img(u); return "%s!%s"%(n,sym(u))
    return "app:%#x"%a
for i,l in enumerate(lines):
    if l.startswith('EXC'):
        print(l)
    if l.startswith('  BT'):
        fr=[int(x,16) for x in l.split()[1:]]
        print("   BT:"," <- ".join(S(a) for a in fr[:9]))
