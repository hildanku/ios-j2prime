import sys,subprocess,mmap,tempfile
P='/home/svega/ipsw-j2-iphone6-1/stage2/System/Library/Caches/com.apple.dyld/dyld_shared_cache_arm64'
f=open(P,'rb'); mm=mmap.mmap(f.fileno(),0,access=mmap.ACCESS_READ)
a=int(sys.argv[1],16); before=int(sys.argv[2]); after=int(sys.argv[3])
lo=a-before*4; off=lo-0x180000000
t=tempfile.NamedTemporaryFile(delete=False); t.write(mm[off:off+(before+after)*4]); t.close()
print(subprocess.run(['aarch64-linux-gnu-objdump','-D','-b','binary','-m','aarch64','--adjust-vma=%#x'%lo,t.name],capture_output=True,text=True).stdout.split('<.data>:')[-1])
