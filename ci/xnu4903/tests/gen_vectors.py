#!/usr/bin/env python3
"""Hasilkan vektor uji (hashlib/hmac/openssl via python 'cryptography' bila ada) untuk j2_crypto_host_test."""
import hashlib, hmac, os, random, subprocess, sys
random.seed(4903)
H = ["md5", "sha1", "sha256", "sha384", "sha512"]
lens = list(range(0, 300)) + [511, 512, 1000, 4096, 65537]
for h in H:
    for n in lens:
        d = bytes(random.randrange(256) for _ in range(n))
        print("HASH", h, d.hex() or "-", hashlib.new(h, d).hexdigest())
    for kl in (0, 1, 20, 64, 65, 129, 200):
        for dl in (0, 1, 55, 64, 100, 300):
            k = bytes(random.randrange(256) for _ in range(kl)); d = bytes(random.randrange(256) for _ in range(dl))
            print("HMAC", h, k.hex() or "-", d.hex() or "-", hmac.new(k, d, h).hexdigest())
try:
    from cryptography.hazmat.primitives.ciphers import Cipher, algorithms, modes
except ImportError:
    sys.stderr.write("modul 'cryptography' tidak ada; AES diuji lewat openssl CLI\n"); Cipher = None
def aes(key, mode, data, iv, enc):
    name = {16: "128", 24: "192", 32: "256"}[len(key)]
    args = ["openssl", "enc", "-aes-%s-%s" % (name, mode), "-K", key.hex(), "-nopad"] + (["-iv", iv.hex()] if iv else []) + ([] if enc else ["-d"])
    return subprocess.run(args, input=data, capture_output=True, check=True).stdout
for kl in (16, 24, 32):
    for nb in (1, 2, 3, 8, 64):
        for _ in range(5):
            k = os.urandom(kl); iv = os.urandom(16); d = os.urandom(16 * nb)
            for enc in (True, False):
                print("CBC", "enc" if enc else "dec", k.hex(), iv.hex(), d.hex(), aes(k, "cbc", d, iv, enc).hex())
                print("ECB", "enc" if enc else "dec", k.hex(), d.hex(), aes(k, "ecb", d, None, enc).hex())
# FIPS-197 C.1: 128-bit
print("ECB enc 000102030405060708090a0b0c0d0e0f 00112233445566778899aabbccddeeff 69c4e0d86a7b0430d8cdb78070b4c55a")
