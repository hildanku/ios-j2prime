#!/usr/bin/env python3
"""Hasilkan tabel konstanta untuk ci/xnu4903/files/j2_crypto.c langsung dari definisi matematisnya
(FIPS 180-4, RFC 1321, FIPS 197), sehingga tak ada salah ketik manual. Keluaran: C ke stdout."""
import math

def primes(n):
    p, k = [], 2
    while len(p) < n:
        if all(k % q for q in p): p.append(k)
        k += 1
    return p

def iroot(x, n):            # akar pangkat n bilangan bulat (lantai)
    lo, hi = 0, 1 << ((x.bit_length() // n) + 2)
    while lo < hi:
        m = (lo + hi + 1) // 2
        if m ** n <= x: lo = m
        else: hi = m - 1
    return lo

def frac64(p, n):           # 64 bit pertama bagian pecahan akar-n(p)
    return iroot(p << (64 * n), n) & (2**64 - 1)

def arr(name, vals, typ, per=4, w=16):
    s = "static const %s %s[%d] = {\n" % (typ, name, len(vals))
    for i in range(0, len(vals), per):
        s += "\t" + ", ".join("0x%0*x%s" % (w, v, "ULL" if w == 16 else "U") for v in vals[i:i+per]) + ",\n"
    return s + "};\n"

P = primes(80)
print("/* ---- dihasilkan oleh scripts/gen_j2_crypto_tables.py ---- */")
print(arr("j2_sha512_K", [frac64(p, 3) for p in P], "uint64_t"))
print(arr("j2_sha512_iv", [frac64(p, 2) for p in P[:8]], "uint64_t"))
print(arr("j2_sha384_iv", [frac64(p, 2) for p in P[8:16]], "uint64_t"))
print(arr("j2_md5_K", [int(abs(math.sin(i + 1)) * 2**32) & 0xffffffff for i in range(64)], "uint32_t", 4, 8))

def gmul(a, b):
    r = 0
    while b:
        if b & 1: r ^= a
        a = ((a << 1) ^ 0x11b) if a & 0x80 else (a << 1)
        b >>= 1
    return r & 0xff
inv = [0] * 256
for a in range(1, 256):
    for b in range(1, 256):
        if gmul(a, b) == 1: inv[a] = b; break
def rotl8(x, s): return ((x << s) | (x >> (8 - s))) & 0xff
sbox = []
for a in range(256):
    b = inv[a]
    sbox.append(b ^ rotl8(b, 1) ^ rotl8(b, 2) ^ rotl8(b, 3) ^ rotl8(b, 4) ^ 0x63)
isbox = [0] * 256
for i, v in enumerate(sbox): isbox[v] = i
def arr8(name, vals):
    s = "static const uint8_t %s[256] = {\n" % name
    for i in range(0, 256, 16):
        s += "\t" + ", ".join("0x%02x" % v for v in vals[i:i+16]) + ",\n"
    return s + "};\n"
print(arr8("j2_sbox", sbox)); print(arr8("j2_isbox", isbox))
assert sbox[0] == 0x63 and sbox[1] == 0x7c and sbox[0x53] == 0xed   # FIPS-197 contoh
