#!/usr/bin/env python3
"""Jendela penampil layar QEMU J2 (framebuffer 540x960 di RAM guest) untuk scripts/qemu-j2.py. Hanya membaca; tak perlu mengulang QEMU.
  python3 scripts/qemu_view.py [--sock mon.sock] [--jeda 2] [--skala 0.68]
Default: soket monitor terbaru milik QEMU yg hidup; bila QEMU diganti, penampil pindah sendiri. Menutup jendela TIDAK mematikan QEMU."""
import argparse, glob, os, socket, tempfile, threading, time
import gi
gi.require_version('Gtk', '3.0'); gi.require_version('GdkPixbuf', '2.0')
from gi.repository import GdkPixbuf, GLib, Gtk
FB, W, H, ST = 0x7fafe000, 540, 960, 2160
ap = argparse.ArgumentParser(); ap.add_argument('--sock'); ap.add_argument('--jeda', type=float, default=2); ap.add_argument('--skala', type=float, default=0.68)
a = ap.parse_args()
tmp = os.path.join(tempfile.mkdtemp(prefix='qview_'), 'fb.bin')


def ambil():
    socks = [a.sock] if a.sock else sorted(glob.glob('/tmp/qj2_*/mon.sock') + glob.glob(os.path.expanduser('~/qtmp/qj2_*/mon.sock')), key=os.path.getmtime, reverse=True)
    for p in socks:
        s = socket.socket(socket.AF_UNIX); s.settimeout(3)
        try:
            s.connect(p); b = b''
            while b'(qemu) ' not in b: b += s.recv(4096)
            s.sendall(b'pmemsave %#x %d "%s"\n' % (FB, ST * H, tmp.encode())); b = b''
            while b'(qemu) ' not in b:                    # prompt kembali = berkas selesai ditulis
                r = s.recv(4096)
                if not r: raise OSError('putus')
                b += r
            d = open(tmp, 'rb').read()
            if len(d) == ST * H: return d
        except OSError: pass
        finally: s.close()
    return None


def tampil(d):
    if d is None: win.set_title('J2 QEMU - tidak berjalan'); return False
    r = bytearray(W * H * 3); r[0::3] = d[2::4]; r[1::3] = d[1::4]; r[2::3] = d[0::4]     # BGRA -> RGB
    pb = GdkPixbuf.Pixbuf.new_from_bytes(GLib.Bytes.new(bytes(r)), GdkPixbuf.Colorspace.RGB, False, 8, W, H, W * 3)
    img.set_from_pixbuf(pb.scale_simple(int(W * a.skala), int(H * a.skala), GdkPixbuf.InterpType.BILINEAR))
    win.set_title('J2 QEMU - ' + time.strftime('%H:%M:%S')); return False


def putar():
    while True: GLib.idle_add(tampil, ambil()); time.sleep(a.jeda)


win = Gtk.Window(title='J2 QEMU'); img = Gtk.Image(); win.add(img); win.set_default_size(int(W * a.skala), int(H * a.skala)); win.set_resizable(False)
win.connect('destroy', Gtk.main_quit); win.show_all()
threading.Thread(target=putar, daemon=True).start(); Gtk.main()
try: os.unlink(tmp); os.rmdir(os.path.dirname(tmp))
except OSError: pass
