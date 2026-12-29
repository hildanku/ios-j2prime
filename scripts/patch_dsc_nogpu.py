#!/usr/bin/env python3
"""Tambal QuartzCore di dyld_shared_cache_arm64 (16H88) DI DALAM image root: tanpa GPU, MTLCreateSystemDefaultDevice() = NULL dan
backboardd memakai perender Metal NULL (crash uji HP #29, QuartzCore+0x30648). `ldr x0,[x0]` -> `b +0x14` (lewati pemakaian perender),
lalu perbarui hash halaman di CodeDirectory. Pakai: patch_dsc_nogpu.py IMG [--tulis]   (tanpa --tulis: hanya periksa, cetak offset)"""
import hashlib, mmap, struct, sys

CODE, PAGE = 0x52F8648, 4096
OLD, NEW = bytes.fromhex("000040f9"), struct.pack("<I", 0x14000000 | (0x14 >> 2))
CTX = bytes.fromhex("f30300aa0f000094000040f9080040f9084d40f9e10300320001 3fd6".replace(" ", ""))  # mov x19..blr x8
HASHOFF = 0x4B655FDF


def find_all(m, pat):
    r, i = [], m.find(pat)
    while i >= 0:
        r.append(i)
        i = m.find(pat, i + 1)
    return r


def main():
    w = "--tulis" in sys.argv
    f = open(sys.argv[1], "r+b" if w else "rb")
    m = mmap.mmap(f.fileno(), 0, access=mmap.ACCESS_WRITE if w else mmap.ACCESS_READ)
    c = find_all(m, CTX)
    assert len(c) == 1, "konteks kode ditemukan %d kali (sudah ditambal / versi lain?)" % len(c)
    code = c[0] + 8
    page = code - CODE % PAGE
    assert page % PAGE == 0 and m[code:code + 4] == OLD
    old = hashlib.sha256(m[page:page + PAGE]).digest()
    h = find_all(m, old)
    assert len(h) == 1, "hash halaman ditemukan %d kali" % len(h)
    if h[0] - code != HASHOFF - CODE:
        print("catatan: cache tidak bersambung di image")
    p = bytearray(m[page:page + PAGE])
    p[code - page:code - page + 4] = NEW
    new = hashlib.sha256(p).digest()
    print("kode  @%#x: %s -> %s" % (code, OLD.hex(), NEW.hex()))
    print("hash  @%#x: %s.. -> %s.." % (h[0], old.hex()[:16], new.hex()[:16]))
    if w:
        m[code:code + 4] = NEW
        m[h[0]:h[0] + 32] = new
        m.flush()
        assert hashlib.sha256(m[page:page + PAGE]).digest() == m[h[0]:h[0] + 32]
        print("DITULIS dan dicek")


main()
