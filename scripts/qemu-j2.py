#!/usr/bin/env python3
"""Jalankan kernel xnu-4903 MT6737T (Mach-O) di QEMU 'virt' (cortex-a53) seperti loader M3h di HP.

  python3 -I scripts/qemu-j2.py [KERNEL.macho] [--adt J2.adt] [--out DIR] [--secs N] [--gdb] [--cmdline STR]

Meniru phase4/m3/m3h_main.c: segmen Mach-O diletakkan di PA = KERN_LOAD + va - vm_teks, ADT dan boot_args tepat di atas
extent kernel, lalu CPU (EL1, MMU/cache mati, FP aktif) mulai di stub kecil: sp=PHYS_BASE+0x1000000, x0=boot_args, br entry.
RAM virt mulai 0x40000000 (sama seperti HP) dengan 1 GiB. Peta I/O (GIC, UART, dll.) BEDA dari HP: hanya berguna untuk
boot paling awal (start.s, arm_vm_init, arm_init sebelum menyentuh perangkat).

Keluaran di DIR (default /tmp/qemu-j2): qemu.log (-d int,guest_errors: ESR/ELR/FAR), regs.txt, console.bin (zona console
ramoops 0x43fce000), console.txt, fb.png (framebuffer 0x7fafe000, 540x960 ARGB). Dengan --gdb: QEMU berhenti di awal
(-s -S), sambungkan: gdb-multiarch -ex 'set architecture aarch64' -ex 'target remote :1234'.
"""
import argparse, os, socket, struct, subprocess, sys, tempfile, time, zlib

PHYS_BASE, MEM_SIZE, KERN_LOAD = 0x44000000, 0x34000000, 0x44004000
VIRT_BASE = 0xfffffff007000000
RAMOOPS_PA, RAMOOPS_SZ = 0x43fce000, 0x10000
FB_PA, FB_W, FB_H = 0x7fafe000, 540, 960
STUB_PA = 0x40200000
SP_PA = PHYS_BASE + 0x1000000
ALIGN = lambda x, a: (x + a - 1) & ~(a - 1)
DEF_CMDLINE = '-v debug=0x14e cpus=1 serial=0'


def macho(path):
    d = open(path, 'rb').read()
    magic, cpu, _, _, ncmds, _, _, _ = struct.unpack('<8I', d[:32])
    assert magic == 0xfeedfacf and cpu == 0x0100000c, 'bukan Mach-O arm64'
    off, segs, entry = 32, [], None
    for _ in range(ncmds):
        cmd, size = struct.unpack('<II', d[off:off + 8])
        if cmd == 0x19:
            name = d[off + 8:off + 24].split(b'\0')[0].decode()
            segs.append((name,) + struct.unpack('<4Q', d[off + 24:off + 56]))
        elif cmd == 0x5:
            entry = struct.unpack('<Q', d[off + 16 + 32 * 8:off + 16 + 33 * 8])[0]
        off += size
    return d, segs, entry


def a64_mov(rd, val):
    """movz/movk untuk konstanta 64-bit ke x<rd>."""
    out = []
    for i in range(4):
        h = (val >> (16 * i)) & 0xffff
        if i == 0:
            out.append(0xd2800000 | (h << 5) | rd)
        elif h:
            out.append(0xf2800000 | (i << 21) | (h << 5) | rd)
    return out


def stub(boot_args_pa, entry_pa):
    w = []
    w += a64_mov(1, 0x300000) + [0xd5181041]            # cpacr_el1 = 0x300000 (FP/SIMD)
    w += a64_mov(1, 0x30d00800) + [0xd5181001]          # sctlr_el1 = nilai loader (MMU/cache mati)
    w += [0xd5033fdf]                                   # isb
    w += a64_mov(2, SP_PA) + [0x9100005f]               # mov sp, x2
    w += a64_mov(0, boot_args_pa)
    w += a64_mov(1, entry_pa) + [0xd61f0020]            # br x1
    return b''.join(struct.pack('<I', x) for x in w)


def boot_args(top, adt_pa, adt_len, cmdline):
    cl = cmdline.encode()[:255].ljust(256, b'\0')
    # susun manual agar offset jelas (lihat bootargs.h: Video@40, machineType@88, deviceTreeP@96, CommandLine@108, bootFlags@368)
    b = bytearray(384)
    struct.pack_into('<HH', b, 0, 2, 2)
    struct.pack_into('<QQQQ', b, 8, VIRT_BASE, PHYS_BASE, MEM_SIZE, top)
    struct.pack_into('<6Q', b, 40, FB_PA, 0, FB_W * 4, FB_W, FB_H, 32 | (1 << 16))
    struct.pack_into('<I', b, 88, 0)
    struct.pack_into('<Q', b, 96, VIRT_BASE + (adt_pa - PHYS_BASE))
    struct.pack_into('<I', b, 104, adt_len)
    b[108:108 + len(cl)] = cl
    struct.pack_into('<QQ', b, 368, 0, MEM_SIZE)
    return bytes(b)


def hmp(sock_path, cmd, wait=0.3):
    s = socket.socket(socket.AF_UNIX); s.settimeout(3); s.connect(sock_path)
    time.sleep(0.1)
    try: s.recv(65536)
    except socket.timeout: pass
    s.sendall(cmd.encode() + b'\n'); time.sleep(wait)
    out = b''
    try:
        while True:
            c = s.recv(65536)
            if not c: break
            out += c
            s.settimeout(0.3)
    except socket.timeout: pass
    s.close()
    return out.decode(errors='replace')


def write_png(path, w, h, bgra, stride):
    rows = bytearray()
    for y in range(h):
        rows.append(0)
        line = bgra[y * stride:y * stride + w * 4]
        for x in range(w):
            b, g, r = line[x * 4], line[x * 4 + 1], line[x * 4 + 2]
            rows += bytes((r, g, b))
    def chunk(t, d):
        c = struct.pack('>I', len(d)) + t + d
        return c + struct.pack('>I', zlib.crc32(t + d) & 0xffffffff)
    open(path, 'wb').write(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 2, 0, 0, 0)) +
                           chunk(b'IDAT', zlib.compress(bytes(rows), 6)) + chunk(b'IEND', b''))


def main():
    root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    ap = argparse.ArgumentParser()
    ap.add_argument('kernel', nargs='?', default=os.path.join(root, 'kernel-src/built/mt6737t.unstripped'))
    ap.add_argument('--adt', default=None, help='ADT sendiri; default: dibangun otomatis dengan mkadt_j2.py --qemu (GIC virt, tick jalan)')
    ap.add_argument('--hp-adt', action='store_true', help='pakai ADT HP (GIC di 0x10220000: di QEMU tak ada tick)')
    ap.add_argument('--out', default='/tmp/qemu-j2')
    ap.add_argument('--secs', type=float, default=10)
    ap.add_argument('--cpu', default='cortex-a53', help='mis. max (punya LSE) untuk melewati instruksi yang HP tak punya')
    ap.add_argument('--gdb', action='store_true', help='-s -S: berhenti di awal, tunggu gdb di :1234')
    ap.add_argument('--cmdline', default=DEF_CMDLINE)
    ap.add_argument('--ramdisk', default=None, help='image disk mentah (mis. HFS+) sebagai root: ditaruh di atas boot_args, ADT /chosen/memory-map/RAMDisk, cmdline rd=md0')
    ap.add_argument('--vblk', default=None, help='image disk mentah sebagai perangkat virtio-blk (root rd=vd0, boot-arg j2_vblk=1); snapshot=on: tulisan tak mengubah berkas')
    ap.add_argument('--fast', action='store_true', help='matikan `-d int` (log tiap exception/syscall/IRQ; ratusan MB per menit dan memperlambat guest); qemu.log tinggal guest_errors/cpu_reset')
    ap.add_argument('--vblk-persist', action='store_true', help='dengan --vblk: TANPA snapshot, tulisan guest mengubah berkas (pakai SALINAN image!)')
    ap.add_argument('--extra', default='', help='opsi QEMU tambahan (string)')
    a = ap.parse_args()
    if a.vblk: a.cmdline += ' j2_vblk=1 rd=vd0'
    os.makedirs(a.out, exist_ok=True)
    d, segs, entry = macho(a.kernel)
    text = next(s for s in segs if s[0] == '__TEXT')[1]
    extent = ALIGN(max(s[1] + s[2] for s in segs if s[2] > 0) - text, 0x4000)
    if a.adt is None:
        a.adt = os.path.join(a.out, 'j2.adt')
        prod = os.path.join(root, 'bahan/ipsw-iphone6-1-12.5.8/n51ap.adt')
        mk = [sys.executable, '-I', os.path.join(root, 'scripts/mkadt_j2.py'), a.adt, '--product', prod]
        if a.hp_adt: a.adt = os.path.join(root, 'phase4/m3/out/j2.adt')
        else:
            rdimg = open(a.ramdisk, 'rb').read() if a.ramdisk else None
            rdsz = ALIGN(len(rdimg), 0x1000) if rdimg else 0
            subprocess.run(mk + ['--qemu'] + (['--ramdisk', '0x44000000,%#x' % rdsz] if rdimg else []), check=True, capture_output=True)
            if rdimg:       # ukuran ADT tak bergantung nilai RAMDisk: bangun ulang setelah PA diketahui
                n0 = len(open(a.adt, 'rb').read()); rd_pa = ALIGN(ALIGN(ALIGN(KERN_LOAD + extent, 0x4000) + n0, 0x4000) + 0x4000, 0x4000)
                subprocess.run(mk + ['--qemu', '--ramdisk', '%#x,%#x' % (rd_pa, rdsz)], check=True, capture_output=True)
                a.cmdline += ' rd=md0'
            a.cmdline += ' gicd_off=0 gicc_off=0x10000'      # GIC virt: GICD di basis, GICC +0x10000
    adt = open(a.adt, 'rb').read()
    adt_pa = ALIGN(KERN_LOAD + extent, 0x4000)
    ba_pa = ALIGN(adt_pa + len(adt), 0x4000); top = ba_pa + 0x4000
    rdimg = open(a.ramdisk, 'rb').read() if a.ramdisk else None
    if rdimg:
        rd_pa = top; top = ALIGN(rd_pa + len(rdimg), 0x4000)
    entry_pa = KERN_LOAD + entry - text
    tmp = tempfile.mkdtemp(prefix='qj2_')
    def put(name, data, pa):
        p = os.path.join(tmp, name); open(p, 'wb').write(data)
        loaders.append(['-device', 'loader,file=%s,addr=%#x,force-raw=on' % (p, pa)])
    loaders = []
    for i, (name, va, vs, fo, fs) in enumerate(segs):
        if fs and vs:
            put('k%d.bin' % i, d[fo:fo + fs], KERN_LOAD + va - text)
            print('  %-14s va=%#x pa=%#x file=%#x' % (name, va, KERN_LOAD + va - text, fs), file=sys.stderr)
    put('adt.bin', adt, adt_pa)
    put('bootargs.bin', boot_args(top, adt_pa, len(adt), a.cmdline), ba_pa)
    if rdimg: put('ramdisk.bin', rdimg, rd_pa); print('ramdisk pa %#x size %#x' % (rd_pa, len(rdimg)), file=sys.stderr)
    put('stub.bin', stub(ba_pa, entry_pa), STUB_PA)
    print('text %#x entry va %#x -> pa %#x; extent %#x; ADT pa %#x; boot_args pa %#x; top %#x' %
          (text, entry, entry_pa, extent, adt_pa, ba_pa, top), file=sys.stderr)
    mon = os.path.join(tmp, 'mon.sock'); log = os.path.join(a.out, 'qemu.log')
    cmd = ['qemu-system-aarch64', '-M', 'virt,gic-version=2', '-cpu', a.cpu, '-m', '1G', '-smp', '1',
           '-display', 'none', '-serial', 'null', '-monitor', 'unix:%s,server,nowait' % mon,
           '-d', ('guest_errors,cpu_reset' if a.fast else 'int,guest_errors,cpu_reset'), '-D', log, '-no-reboot']
    for l in loaders: cmd += l
    cmd += ['-device', 'loader,addr=%#x,cpu-num=0' % STUB_PA]
    if a.gdb: cmd += ['-s', '-S']
    if a.vblk:
        cmd += ['-global', 'virtio-mmio.force-legacy=false', '-drive', 'if=none,id=hd0,format=raw,snapshot=%s,file=%s' % ('off' if a.vblk_persist else 'on', a.vblk), '-device', 'virtio-blk-device,drive=hd0']
    if a.extra: cmd += a.extra.split()
    print(' '.join(cmd), file=sys.stderr)
    p = subprocess.Popen(cmd)
    try:
        if a.gdb:
            print('QEMU menunggu gdb di :1234 (Ctrl-C untuk berhenti)', file=sys.stderr); p.wait()
        else:
            for _ in range(50):
                if os.path.exists(mon): break
                time.sleep(0.1)
            time.sleep(a.secs)
            if p.poll() is not None:
                print('QEMU keluar sendiri (rc=%s)' % p.returncode, file=sys.stderr)
            else:
                hmp(mon, 'stop')
                r = hmp(mon, 'info registers', 0.6)
                open(os.path.join(a.out, 'regs.txt'), 'w').write(r[r.rfind('\x1b[K') + 1:] if '\x1b[K' in r else r)
                for nm, pa, sz in (('console.bin', RAMOOPS_PA, RAMOOPS_SZ), ('fb.bin', FB_PA, FB_W * 4 * FB_H)):
                    o = hmp(mon, 'pmemsave %#x %d "%s"' % (pa, sz, os.path.join(a.out, nm)), 0.8)
                    if not os.path.exists(os.path.join(a.out, nm)): print('pmemsave %s gagal: %r' % (nm, o[-200:]), file=sys.stderr)
                hmp(mon, 'quit')
    finally:
        try: p.wait(timeout=5)
        except Exception: p.kill()
    cp = os.path.join(a.out, 'console.bin')
    if os.path.exists(cp):
        c = open(cp, 'rb').read()
        if c[:4] == b'DBGC':
            n = struct.unpack('<I', c[8:12])[0]
            txt = c[12:12 + n].decode(errors='replace'); open(os.path.join(a.out, 'console.txt'), 'w').write(txt)
            print('--- console (%d byte) ---\n%s' % (n, txt))
        else:
            print('console: header BUKAN DBGC (kernel belum mencapai serial_init): %r' % c[:16])
    fp = os.path.join(a.out, 'fb.bin')
    if os.path.exists(fp):
        fb = open(fp, 'rb').read()
        write_png(os.path.join(a.out, 'fb.png'), FB_W, FB_H, fb, FB_W * 4)
        print('fb non-nol: %s' % any(fb))
    if os.path.exists(os.path.join(a.out, 'regs.txt')):
        print('--- regs ---'); print(open(os.path.join(a.out, 'regs.txt')).read()[:1500])
    print('--- log QEMU (ringkas) ---')
    try:
        lines = open(log).read().splitlines()
        print('\n'.join(lines[:60] + (['...'] if len(lines) > 90 else []) + lines[-30:] if len(lines) > 90 else lines))
    except OSError: pass


if __name__ == '__main__':
    main()
