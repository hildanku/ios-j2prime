#!/usr/bin/env python3
"""Buat boot.img uji dari boot.img stok SM-G532G: HANYA kernel yang diganti.
Ramdisk, DT (DTBH), cmdline, alamat, dan trailer stok dipertahankan. Field id
(SHA-1) dihitung ulang sama seperti mkbootimg (sudah diverifikasi cocok dengan
header stok).
Pakai: python3 -I scripts/mkboot_j2.py STOK.img KERNEL.bin OUT.img"""
import hashlib, struct, sys

def pg(n, ps): return (n + ps - 1) // ps * ps

def main(stock, kern, out):
    d = open(stock, 'rb').read(); k = open(kern, 'rb').read()
    assert d[:8] == b'ANDROID!'
    ks, ka, rs, ra, ss, sa, ta, ps, dts, osv = struct.unpack('<10I', d[8:48])
    ko = ps; ro = ko + pg(ks, ps); so = ro + pg(rs, ps); do = so + pg(ss, ps); end = do + pg(dts, ps)
    ramdisk, second, dt, trailer = d[ro:ro+rs], d[so:so+ss], d[do:do+dts], d[end:]
    assert dt[:4] == b'DTBH' and ss == 0
    hdr = bytearray(d[:ps])
    struct.pack_into('<I', hdr, 8, len(k))
    h = hashlib.sha1()
    for blob in (k, ramdisk, second):
        h.update(blob); h.update(struct.pack('<I', len(blob)))
    h.update(dt); h.update(struct.pack('<I', dts))
    hdr[576:608] = h.digest().ljust(32, b'\0')
    pad = lambda b: b + b'\0' * (pg(len(b), ps) - len(b))
    img = bytes(hdr) + pad(k) + pad(ramdisk) + pad(second) + pad(dt) + trailer
    open(out, 'wb').write(img)
    print(f'{out}: {len(img)} byte; kernel {len(k)} B; ramdisk/dt/trailer stok utuh; id={h.hexdigest()}')

if __name__ == '__main__':
    main(*sys.argv[1:4])
