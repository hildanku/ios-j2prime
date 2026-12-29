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
N = size // B
G2 = 512                                    # 2 GiB: dd TWRP (32-bit) tak bisa melompat sejauh itu -> loop baca-saja dgn offset
LOOP = "/dev/block/loop7"
SETUP = "losetup %s >/dev/null 2>&1 || losetup -r -o 2147483648 %s %s; " % (LOOP, LOOP, DEV)


def src(i):
    return (DEV, i, "") if i < G2 else (LOOP, i - G2, SETUP)


GRP = 32                                    # hash per 128 MiB; kelompok yang putus diulang


def hashes(a, c):
    d, a2, pre = src(a)                     # kelompok 32 tak pernah melintasi batas 512
    sh = pre + "i=%d; while [ $i -lt %d ]; do dd if=%s bs=4194304 skip=$i count=1 2>/dev/null | md5sum | cut -c1-32; i=$((i+1)); done" % (a2, a2 + c, d)
    for t in range(20):
        try:
            r = subprocess.run(["adb", "shell", sh], stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, text=True, timeout=120).stdout.split()
        except subprocess.TimeoutExpired:
            r = []
        if len(r) == c and all(len(x) == 32 for x in r):
            return r
        time.sleep(5)
    sys.exit("GAGAL hash potongan %d" % a)


diff = []
with open(p, "r+b") as f:
    for a in range(0, N, GRP):
        c = min(GRP, N - a)
        for k, h in enumerate(hashes(a, c)):
            if hashlib.md5(f.read(B)).hexdigest() != h:
                diff.append((a + k, h))
        print("%d/%d dicek, %d beda (%.0f dtk)" % (a + c, N, len(diff), time.time() - t0), flush=True)
    if size % B:
        diff.append((N, None))
    print("%d potongan beda dari %d (%.0f dtk)" % (len(diff), n, time.time() - t0), flush=True)
    for i, h in diff:
        want = min(B, size - i * B)
        for t in range(20):
            d = subprocess.run(["adb", "exec-out", "%sdd if=%s bs=4194304 skip=%d count=1 2>/dev/null" % (lambda q: (q[2], q[0], q[1]))(src(i))], stdout=subprocess.PIPE).stdout
            if len(d) >= want and (h is None or hashlib.md5(d).hexdigest() == h):
                break
            time.sleep(3)
        else:
            sys.exit("GAGAL potongan %d" % i)
        f.seek(i * B)
        f.write(d[:want])
print("SELESAI %.0f dtk" % (time.time() - t0))
subprocess.run(["adb", "shell", "losetup -d " + LOOP])
