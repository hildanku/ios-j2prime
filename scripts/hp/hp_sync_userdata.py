#!/usr/bin/env python3
"""Perbarui salinan lokal userdata p29 dgn mengambil HANYA potongan 4 MiB yang berubah (HP di TWRP; hanya baca di HP).
Pakai: python3 -I hp_sync_userdata.py SALINAN.img      (SALINAN diubah di tempat; ukurannya menentukan jangkauan)"""
import hashlib, os, subprocess, sys, time
B = 4 << 20
DEV = "/dev/block/mmcblk0p29"
p = sys.argv[1]
n = os.path.getsize(p) // B + (os.path.getsize(p) % B > 0)
size = os.path.getsize(p)
t0 = time.time()
sh = "i=0; while [ $i -lt %d ]; do dd if=%s bs=4194304 skip=$i count=1 2>/dev/null | md5sum | cut -c1-32; i=$((i+1)); done" % (size // B, DEV)
r = subprocess.Popen(["adb", "shell", sh], stdout=subprocess.PIPE, text=True)
diff = []
with open(p, "r+b") as f:
    i = 0
    for line in r.stdout:
        h = line.strip()
        if len(h) != 32:
            sys.exit("jawaban aneh: %r" % h)
        if hashlib.md5(f.read(B)).hexdigest() != h:
            diff.append((i, h))
        i += 1
    if i != size // B:
        sys.exit("putus di potongan %d/%d" % (i, size // B))
    if size % B:
        diff.append((i, None))
    print("%d potongan beda dari %d (%.0f dtk)" % (len(diff), n, time.time() - t0), flush=True)
    for i, h in diff:
        want = min(B, size - i * B)
        for t in range(5):
            d = subprocess.run(["adb", "exec-out", "dd if=%s bs=4194304 skip=%d count=1 2>/dev/null" % (DEV, i)], stdout=subprocess.PIPE).stdout
            if len(d) >= want and (h is None or hashlib.md5(d).hexdigest() == h):
                break
        else:
            sys.exit("GAGAL potongan %d" % i)
        f.seek(i * B)
        f.write(d[:want])
print("SELESAI %.0f dtk" % (time.time() - t0))
