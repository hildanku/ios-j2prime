#!/usr/bin/env python3
"""Baca berkas dari volume iOS di p29 LANGSUNG dari HP (TWRP), hanya blok yang perlu, tanpa menyalin image 3,9 GB. HANYA BACA.
Pakai: hp_hfs_peek.py ls /private/var/mobile/Library/Logs/CrashReporter      (rekursif, dgn ukuran dan waktu)
       hp_hfs_peek.py get JALUR DIR_KELUARAN [--maks-mb 20]                    (berkas atau folder; keluaran harus di luar git)
       J2_IMG=berkas.img hp_hfs_peek.py ...                                      (baca image lokal, bukan HP)"""
import os, struct, subprocess, sys, time
DEV, LOOP, G2 = "/dev/block/mmcblk0p29", "/dev/block/loop7", 2 << 30
cache, total = {}, 0
IMG = os.environ.get("J2_IMG")
fimg = open(IMG, "rb") if IMG else None
CH = 256 << 10


def adb(c):
    return subprocess.run(["adb", "exec-out", c], stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, timeout=120).stdout


def chunk(i, n=1):
    """dd TWRP 32-bit tak bisa melompat >= 2 GiB: pakai loop baca-saja ber-offset"""
    global total
    off = i * CH
    if fimg:
        total += n * CH
        return os.pread(fimg.fileno(), n * CH, off).ljust(n * CH, b"\0")
    d, k = (DEV, i) if off < G2 else (LOOP, i - G2 // CH)
    for _ in range(4):
        b = adb("dd if=%s bs=%d skip=%d count=%d 2>/dev/null" % (d, CH, k, n))
        if len(b) == n * CH:
            total += len(b)
            return b
        time.sleep(1)
    sys.exit("gagal membaca potongan %d" % i)


def rd(off, n):
    a, z = off // CH, (off + n - 1) // CH
    i = a
    while i <= z:
        if i in cache:
            i += 1
            continue
        j = i
        while j <= z and j not in cache and j - i < 16 and (j * CH < G2) == (i * CH < G2):
            j += 1
        b = chunk(i, j - i)
        for k in range(i, j):
            cache[k] = b[(k - i) * CH:(k - i + 1) * CH]
        i = j
    s = b"".join(cache[k] for k in range(a, z + 1))
    return s[off - a * CH:off - a * CH + n]


def fork(b):
    size, _, nb = struct.unpack(">QII", b[:16])
    return size, [e for e in struct.iter_unpack(">II", b[16:80]) if e[1]], nb


def fread(fk, off, n):
    size, ext, nb = fk
    if sum(e[1] for e in ext) < nb:
        raise IOError("berkas terpecah > 8 bagian")
    out, n = b"", min(n, size - off)
    for s, c in ext:
        L = c * BS
        if off < L and n > 0:
            k = min(n, L - off)
            out += rd(s * BS + off, k)
            n -= k
            off = 0
        else:
            off -= L
    return out


if len(sys.argv) < 3:
    sys.exit(__doc__)
if not IMG and adb("readlink /dev/block/platform/mtk-msdc.0/11230000.msdc0/by-name/userdata").strip() != DEV.encode():
    sys.exit("userdata BUKAN p29 / HP bukan di TWRP")
IMG or adb("losetup %s >/dev/null 2>&1 || losetup -r -o %d %s %s" % (LOOP, G2, LOOP, DEV))
vh = rd(1024, 512)
assert vh[:2] in (b"H+", b"HX")
BS = struct.unpack(">I", vh[40:44])[0]
free = struct.unpack(">I", vh[48:52])[0]
print("volume: bersih=%s, bebas %.0f MB" % (bool(struct.unpack(">I", vh[4:8])[0] & 0x100), free * BS / 1e6), file=sys.stderr)
CAT = fork(vh[272:352])
hd = fread(CAT, 0, 512)
ROOT, NS = struct.unpack(">I", hd[16:20])[0], struct.unpack(">H", hd[32:34])[0]


def node(n):
    b = fread(CAT, n * NS, NS)
    nx, _, kind, _, cnt = struct.unpack(">IIbBH", b[:12])
    o = [struct.unpack(">H", b[NS - 2 * (i + 1):NS - 2 * i])[0] for i in range(cnt + 1)]
    return nx, kind, [b[o[i]:o[i + 1]] for i in range(cnt)]


def key(r):
    kl, par, nl = struct.unpack(">HIH", r[:8])
    return par, r[8:8 + 2 * nl].decode("utf-16-be", "replace"), r[2 + kl + (kl & 1):]


def children(cnid):
    n = ROOT
    while True:
        nx, kind, rs = node(n)
        if kind == -1:
            break
        pick = None
        for r in rs:                               # anak terakhir dgn kunci induk < cnid (atau anak pertama)
            p, _, v = key(r)
            if pick is None or p < cnid:
                pick = struct.unpack(">I", v[:4])[0]
        n = pick
    while True:
        for r in rs:
            p, nm, v = key(r)
            if p > cnid:
                return
            if p == cnid:
                t = struct.unpack(">H", v[:2])[0]
                if t in (1, 2):
                    yield nm, t, struct.unpack(">I", v[8:12])[0], struct.unpack(">I", v[16:20])[0] - 2082844800, v
        if not nx:
            return
        nx, kind, rs = node(nx)


def resolve(path):
    cur = (path, 1, 2, 0, None)
    for part in [p for p in path.split("/") if p]:
        for c in children(cur[2]):
            if c[0] == part:
                cur = c
                break
        else:
            sys.exit("tak ada: " + part + " di " + path)
    return cur


def walk(e, path):
    if e[1] == 2:
        yield path, e
        return
    for c in list(children(e[2])):
        yield from walk(c, path + "/" + c[0])


src = sys.argv[2].rstrip("/")
lim = float(sys.argv[sys.argv.index("--maks-mb") + 1]) * 1e6 if "--maks-mb" in sys.argv else 20e6
done = 0
for p, e in walk(resolve(src), src):
    fk = fork(e[4][88:168])
    print("%s %9d %s" % (time.strftime("%m-%d %H:%M:%S", time.gmtime(e[3])), fk[0], p))
    if sys.argv[1] == "get":
        done += fk[0]
        if done > lim:
            sys.exit("batas ukuran tercapai")
        out = os.path.join(sys.argv[3], p.strip("/").replace("/", "__"))
        os.makedirs(sys.argv[3], exist_ok=True)
        try:
            open(out, "wb").write(fread(fk, 0, fk[0]))
        except IOError as x:
            print("  dilewati:", x)
IMG or adb("losetup -d %s" % LOOP)
print("dibaca dari %s: %.1f MB" % (IMG or "HP", total / 1e6), file=sys.stderr)
