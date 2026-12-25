#!/usr/bin/env python3
"""Simbolkan dan bongkar (disassemble) alamat VA di kernel Mach-O arm64 (untuk analisis log QEMU/HP).

  python3 -I scripts/kdis.py KERNEL.macho ADDR [ADDR...] [-b SEBELUM] [-a SESUDAH]    (ADDR hex VA)
  python3 -I scripts/kdis.py KERNEL.macho --sym NAMA                                     (cari simbol)
Butuh aarch64-linux-gnu-objdump (binutils-aarch64-linux-gnu)."""
import bisect, struct, subprocess, sys, tempfile, os

def load(path):
    d = open(path, 'rb').read()
    ncmds = struct.unpack('<I', d[16:20])[0]; off = 32; segs = []; syms = []
    for _ in range(ncmds):
        cmd, size = struct.unpack('<II', d[off:off + 8])
        if cmd == 0x19:
            segs.append(struct.unpack('<4Q', d[off + 24:off + 56]))
        elif cmd == 0x2:
            symoff, nsyms, stroff, strsize = struct.unpack('<4I', d[off + 8:off + 24])
            for i in range(nsyms):
                n_strx, n_type, n_sect, n_desc, n_value = struct.unpack('<IBBHQ', d[symoff + i * 16:symoff + i * 16 + 16])
                if n_type & 0xe0 == 0 and (n_type & 0xe) == 0xe and n_value:
                    e = d.index(b'\0', stroff + n_strx)
                    syms.append((n_value, d[stroff + n_strx:e].decode(errors='replace')))
        off += size
    syms.sort()
    return d, segs, syms

def sym_at(syms, keys, a):
    i = bisect.bisect_right(keys, a) - 1
    return (syms[i][1], a - syms[i][0]) if i >= 0 else ('?', 0)

def main():
    args = sys.argv[1:]
    before, after = 8, 8
    if '-b' in args: i = args.index('-b'); before = int(args[i + 1]); del args[i:i + 2]
    if '-a' in args: i = args.index('-a'); after = int(args[i + 1]); del args[i:i + 2]
    kern = args[0]; d, segs, syms = load(kern); keys = [s[0] for s in syms]
    if args[1] == '--sym':
        for v, n in syms:
            if args[2] in n: print('%#x %s' % (v, n))
        return
    for ar in args[1:]:
        a = int(ar, 16); name, o = sym_at(syms, keys, a)
        print('== %#x  %s+%#x' % (a, name, o))
        lo, hi = a - before * 4, a + (after + 1) * 4
        seg = next((s for s in segs if s[0] <= a < s[0] + s[1] and s[3]), None)
        if not seg: print('   (di luar segmen berisi file)'); continue
        va, vs, fo, fs = seg; lo = max(lo, va); hi = min(hi, va + fs)
        blob = d[fo + lo - va:fo + hi - va]
        t = tempfile.NamedTemporaryFile(delete=False); t.write(blob); t.close()
        out = subprocess.run(['aarch64-linux-gnu-objdump', '-D', '-b', 'binary', '-m', 'aarch64', '--adjust-vma=%#x' % lo, t.name],
                             capture_output=True, text=True).stdout
        os.unlink(t.name)
        for l in out.splitlines():
            if ':\t' in l:
                mark = '=>' if l.strip().startswith('%x:' % a) else '  '
                print(mark, l)

if __name__ == '__main__':
    main()
