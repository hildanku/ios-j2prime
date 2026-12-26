import os,shutil,subprocess,sys
R=os.path.expanduser('~/ipsw-j2-iphone6-1/rootfs'); S=os.path.expanduser('~/ipsw-j2-iphone6-1/stage2')
miss=[l.strip() for l in open('/tmp/miss.txt') if l.strip()]
comp=[os.path.join(R,f) for f in miss if os.path.isfile(os.path.join(R,f+':com.apple.decmpfs'))]
print("ada:",sum(os.path.isfile(os.path.join(R,f)) for f in miss),"decmpfs:",len(comp))
r=subprocess.run([sys.executable,'-I','scripts/decmpfs_j2.py']+comp,capture_output=True,text=True)
bad=[l for l in (r.stdout+r.stderr).splitlines() if 'GAGAL' in l.upper()]
print("gagal:",len(bad)); [print(b[:160]) for b in bad[:10]]
n=0
for f in miss:
    src=os.path.join(R,f); dst=os.path.join(S,f)
    if os.path.islink(src) or not os.path.isfile(src) or os.path.getsize(src)==0: continue
    os.makedirs(os.path.dirname(dst),exist_ok=True); shutil.copy2(src,dst); n+=1
print("disalin:",n)
