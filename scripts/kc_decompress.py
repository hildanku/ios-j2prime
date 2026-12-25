#!/usr/bin/env python3
"""Dekompres kernelcache IM4P berformat 'complzss' (iOS 7-12 arm64).
Pakai:  python3 -I scripts/kc_decompress.py IN_kernelcache OUT_macho
Memeriksa ukuran dan Adler-32 dari header 'comp' sebelum menulis berkas.
Header 'comp' (big-endian): sig 'comp', type 'lzss', adler32, ukuran asli,
ukuran terkompres, versi; data LZSS mulai di offset 0x180."""
import struct, sys, zlib

def lzss(src, out_size):
    N, F, TH = 4096, 18, 2
    buf = bytearray(b' ' * N)
    r = N - F
    out = bytearray()
    i = 0
    flags = 0
    while len(out) < out_size and i < len(src):
        flags >>= 1
        if not (flags & 0x100):
            flags = src[i] | 0xFF00
            i += 1
            if i >= len(src):
                break
        if flags & 1:
            c = src[i]; i += 1
            out.append(c); buf[r] = c; r = (r + 1) & (N - 1)
        else:
            if i + 1 >= len(src):
                break
            a, b = src[i], src[i + 1]; i += 2
            pos = a | ((b & 0xF0) << 4)
            ln = (b & 0x0F) + TH + 1
            for k in range(ln):
                c = buf[(pos + k) & (N - 1)]
                out.append(c); buf[r] = c; r = (r + 1) & (N - 1)
    return bytes(out[:out_size])

def main(inp, outp):
    d = open(inp, 'rb').read()
    p = d.find(b'complzss')
    if p < 0:
        sys.exit('tidak ada header complzss')
    sig, typ, adler, usize, csize, ver = struct.unpack('>4s4s4I', d[p:p + 24])
    data = d[p + 0x180:p + 0x180 + csize]
    print(f'versi={ver} terkompresi={csize} asli={usize} adler32=0x{adler:08x}')
    out = lzss(data, usize)
    a = zlib.adler32(out) & 0xFFFFFFFF
    print(f'hasil: {len(out)} byte, adler32=0x{a:08x}')
    if len(out) != usize or a != adler:
        sys.exit('GAGAL: ukuran/adler32 tidak cocok')
    open(outp, 'wb').write(out)
    print('OK ->', outp)

if __name__ == '__main__':
    main(*sys.argv[1:3])
