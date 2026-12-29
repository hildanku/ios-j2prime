#!/usr/bin/env python3
"""Tulis image root ke userdata p29 dgn HANYA mengirim potongan 4 MiB yang berbeda, lalu verifikasi SELURUH image (MD5 tiap potongan). HP di TWRP.
Pakai: python3 -I hp_write_userdata_delta.py IMG SHA256            -> hanya hitung selisih (baca)
       J2_CONFIRM_USERDATA=ya python3 -I hp_write_userdata_delta.py IMG SHA256   -> tulis; WAJIB izin user eksplisit (partisi, ukuran, sha256)."""
import hashlib, os, subprocess, sys, tempfile, time
from concurrent.futures import ThreadPoolExecutor
B, BLK, G2, GRP = 4 << 20, 4096, 512, 32
DEV, LOOP = "/dev/block/mmcblk0p29", "/dev/block/loop0"
BY = "/dev/block/platform/mtk-msdc.0/11230000.msdc0/by-name/userdata"
ADB = os.environ.get("J2_ADB", "adb")
img, want = sys.argv[1], sys.argv[2]
size = os.path.getsize(img)
assert size % BLK == 0
N = (size + B - 1) // B
t0 = time.time()


def sh(cmd, tmo=180):
    try:
        return subprocess.run([ADB, "shell", cmd], stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, text=True, timeout=tmo).stdout.replace("\r", "").split()
    except subprocess.TimeoutExpired:
        return []


def stop(m):
    sh("losetup -d %s" % LOOP)
    sys.exit("BERHENTI: " + m)


def where(i):
    """dd TWRP (32-bit) tak bisa melompat >= 2 GiB -> lewat loop ber-offset"""
    return (DEV, i, "") if i < G2 else (LOOP, i - G2, "losetup %s >/dev/null 2>&1 || losetup -o 2147483648 %s %s; " % (LOOP, LOOP, DEV))


def local(f, i):
    return os.pread(f.fileno(), B, i * B)      # aman dipakai beberapa utas


def phone(a, c):
    d, k, pre = where(a)
    if (a + c) * B > size:                      # potongan ekor: baca persis sepanjang image
        assert c == 1
        body = "dd if=%s bs=%d skip=%d count=%d 2>/dev/null | md5sum | cut -c1-32" % (d, BLK, k * (B // BLK), (size - a * B) // BLK)
    else:
        body = "i=%d; while [ $i -lt %d ]; do dd if=%s bs=%d skip=$i count=1 2>/dev/null | md5sum | cut -c1-32; i=$((i+1)); done" % (k, k + c, d, B)
    for _ in range(20):
        r = sh(pre + body)
        if len(r) == c and all(len(x) == 32 for x in r):
            return r
        time.sleep(3)
    stop("HP tak menjawab hash potongan %d" % a)


def compare(f, label):
    """3 kelompok sekaligus: HP punya 4 inti, md5 di TWRP yang membatasi"""
    grp, a = [], 0
    while a < N:
        c = min(GRP, N - a)
        if (a + c) * B > size:
            c = c - 1 or 1
        grp.append((a, c))
        a += c

    def one(g):
        a, c = g
        hp = phone(a, c)
        return [a + k for k, h in enumerate(hp) if hashlib.md5(local(f, a + k)).hexdigest() != h]

    bad = []
    with ThreadPoolExecutor(3) as ex:
        for (a, c), b in zip(grp, ex.map(one, grp)):
            bad += b
            print("%s %d/%d, beda %d (%.0f dtk)" % (label, a + c, N, len(bad), time.time() - t0), flush=True)
    return bad


if sh("cat /proc/version >/dev/null; readlink %s" % BY) != [DEV]:
    stop("userdata BUKAN p29 / HP bukan di TWRP")
if sh("grep -c mmcblk0p29 /proc/mounts") != ["0"]:
    stop("p29 sedang di-mount")
psz = sh("cat /sys/class/block/mmcblk0p29/size")
if not psz or int(psz[0]) * 512 < size:
    stop("image lebih besar dari partisi")


def sha_local():
    h = hashlib.sha256()
    with open(img, "rb") as g:
        for x in iter(lambda: g.read(B), b""):
            h.update(x)
    return h.hexdigest()


with open(img, "rb") as f:
    with ThreadPoolExecutor(1) as ex:           # hash lokal bersamaan dgn baca HP; keduanya selesai SEBELUM menulis
        hs = ex.submit(sha_local)
        bad = compare(f, "periksa")
        if hs.result() != want:
            stop("sha256 image lokal != harapan")
    print("%d potongan (%d MiB) harus ditulis" % (len(bad), len(bad) * 4))
    if os.environ.get("J2_CONFIRM_USERDATA") != "ya":
        stop("hanya periksa; tidak menulis")
    with tempfile.TemporaryDirectory() as td:
        for n, i in enumerate(bad, 1):
            d = local(f, i)
            m = hashlib.md5(d).hexdigest()
            open(td + "/c", "wb").write(d)
            dev, k, pre = where(i)
            for _ in range(10):
                subprocess.run([ADB, "push", td + "/c", "/tmp/j2d.bin"], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=120)
                if (sh("md5sum /tmp/j2d.bin | cut -c1-32")) == [m] and sh(
                        pre + "dd if=/tmp/j2d.bin of=%s bs=%d seek=%d conv=notrunc,fsync 2>/dev/null; echo RC=$?" % (dev, BLK, k * (B // BLK))) == ["RC=0"]:
                    break
                time.sleep(3)
            else:
                stop("gagal menulis potongan %d" % i)
            if n % 10 == 0 or n == len(bad):
                print("tulis %d/%d (%.0f dtk)" % (n, len(bad), time.time() - t0), flush=True)
    sh("rm -f /tmp/j2d.bin; sync; losetup -d %s; echo 3 > /proc/sys/vm/drop_caches" % LOOP)
    left = compare(f, "verifikasi")
    if left:
        stop("verifikasi: %d potongan masih beda" % len(left))
    sh("losetup -d %s" % LOOP)
print("SELESAI: seluruh image COCOK (%.0f dtk)" % (time.time() - t0))
