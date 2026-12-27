"""Pustaka kecil di atas dsc_ioconnect_j2.py (impor tanpa menjalankan main): ekspor image, bongkar fungsi di alamat.
  python3 -I scripts/dsc_lib_j2.py IMAGE_SUBSTR exports [REGEX]      -> daftar ekspor
  python3 -I scripts/dsc_lib_j2.py IMAGE_SUBSTR dis NAMA|0xALAMAT [N_INSTR=200]"""
import sys, os, re, importlib.util, subprocess, tempfile
sp = importlib.util.spec_from_file_location('dscio', os.path.join(os.path.dirname(os.path.abspath(__file__)), 'dsc_ioconnect_j2.py'))
d = importlib.util.module_from_spec(sp); sp.loader.exec_module(d)
def dis(addr, n):
    o = d.a2o(addr); t = tempfile.NamedTemporaryFile(delete=False); t.write(d.mm[o:o + 4 * n]); t.close()
    out = subprocess.run(['aarch64-linux-gnu-objdump', '-D', '-b', 'binary', '-m', 'aarch64', '--adjust-vma=%#x' % addr, t.name], capture_output=True, text=True).stdout
    return out.split('<.data>:')[-1]
if __name__ == '__main__':
    img = d.find_img(sys.argv[1]); ex = d.exports(img[0])
    if sys.argv[2] == 'exports':
        rx = re.compile(sys.argv[3]) if len(sys.argv) > 3 else None
        for n, a in sorted(ex.items(), key=lambda x: x[1]):
            if not rx or rx.search(n): print('%#x %s' % (a, n))
    else:
        t = sys.argv[3]; a = int(t, 16) if t.startswith('0x') else ex[t]
        print(dis(a, int(sys.argv[4]) if len(sys.argv) > 4 else 200))
