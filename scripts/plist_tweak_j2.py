#!/usr/bin/env python3
"""Ubah plist LaunchDaemon di stage untuk percobaan boot QEMU (bukan untuk HP).

  python3 -I scripts/plist_tweak_j2.py STAGE [--runatload LABEL...] [--stderr-console LABEL...]

- --runatload      : set RunAtLoad=True (daemon on-demand dipaksa jalan saat launchd memuatnya).
- --stderr-console : set StandardErrorPath=/dev/console supaya pesan stderr daemon (mis. "terminating with
                     uncaught exception of type ...") terlihat di konsol QEMU.
LABEL dicocokkan dengan kunci Label (atau nama berkas tanpa .plist).

PENTING: berkas di stage berupa hardlink ke rootfs hasil ekstraksi. Berkas lama TIDAK ditimpa di tempat
(itu akan mengubah inode rootfs juga); berkas baru ditulis ke nama sementara lalu rename (mengganti entri
direktori saja). Plist asli disalin sekali ke STAGE/../plist-orig/ untuk pembanding.
"""
import argparse, os, plistlib, shutil, sys

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('stage')
    ap.add_argument('--runatload', nargs='*', default=[])
    ap.add_argument('--stderr-console', nargs='*', default=[])
    a = ap.parse_args()
    d = os.path.join(a.stage, 'System/Library/LaunchDaemons')
    orig = os.path.join(os.path.dirname(os.path.abspath(a.stage)), 'plist-orig')
    os.makedirs(orig, exist_ok=True)
    want_r, want_e = set(a.runatload), set(a.stderr_console)
    seen = set()
    for fn in sorted(os.listdir(d)):
        if not fn.endswith('.plist'):
            continue
        p = os.path.join(d, fn)
        if os.path.islink(p) or not os.path.isfile(p):
            continue
        try:
            with open(p, 'rb') as f:
                pl = plistlib.load(f)
        except Exception as e:
            print('lewati (tak terbaca):', fn, e)
            continue
        names = {pl.get('Label', ''), fn[:-6]}
        r, e = bool(names & want_r), bool(names & want_e)
        if not (r or e):
            continue
        seen |= names
        bak = os.path.join(orig, fn)
        if not os.path.exists(bak):
            shutil.copy2(p, bak)
        if r:
            pl['RunAtLoad'] = True
        if e:
            pl['StandardErrorPath'] = '/dev/console'
        tmp = p + '.new'
        with open(tmp, 'wb') as f:
            plistlib.dump(pl, f, fmt=plistlib.FMT_XML)
        os.replace(tmp, p)
        print('diubah:', fn, 'RunAtLoad' if r else '', 'stderr->console' if e else '')
    miss = (want_r | want_e) - seen
    for m in sorted(miss):
        print('TIDAK DITEMUKAN:', m)
    return 1 if miss else 0

if __name__ == '__main__':
    sys.exit(main())
