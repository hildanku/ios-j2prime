# Skrip gdb untuk QEMU (ios-j2prime)

Dipakai dengan `gdb-multiarch -batch -x SKRIP`. **Kecuali skrip yang memakai `J2K`, alamat kernel di dalam skrip dikodekan keras untuk SATU build** (mis. `0xfffffff0071de984` =
instruksi `blr x8` pemanggil `sy_call` di `sleh_synchronous`, `SYSENT=0xfffffff00709c7f0`). Setelah kernel dibangun ulang, cari ulang alamatnya:
`python3 -I scripts/kdis.py KERNEL --sym NAMA` dan pindai `sleh_synchronous` mencari dua `blr x8` (yang kedua = dispatch syscall).

| skrip | fungsi |
|---|---|
| `j2_at.py` | attach ke QEMU yang SEDANG JALAN (`--extra=-s`, tunggu ~70 dtk), cetak PC/LR/register dan ikuti rantai OID sysctl (mendeteksi siklus) |
| `j2_cs2.py` / `j2_cs3.py` | lacak `csops`/`csops_audittoken` (pid, ops, hasil) dan `load_code_signature`/`ubc_cs_blob_add` (hasil) |
| `j2_trace2.py` | lacak syscall + nilai kembali (errno) sampai `exit`; butuh `/tmp/x-gdb-m/sysnames.json` (nomor->nama dari `bsd/kern/syscalls.master`) |
| `j2_trace4.py` | cek apakah kernel mencoba membuat thread workqueue (`workq_schedule_creator`, `workq_add_new_idle_thread`, `workq_create_threadstack`) |
| `j2_tr.py` | lacak 4000 syscall: SANGAT LAMBAT (~1,5 dtk/syscall). Pakai boot-arg `j2_systrace=1` (patch 2300) sebagai gantinya |
| `j2_tdswitch.py` | alihkan dump ulang patch 4300 ke proses lain (`J2NAMES=a,b,c`) + kosongkan log ramoops; `J2K=KERNEL` |
| `j2_launchdq.py` | lacak keputusan launchd (iOS 12.5.8) menjalankan/menunda layanan; `J2USC=<alamat _mach_syscall>` |
| `j2_ldtimer.py` | timer kevent milik launchd: dipasang, diubah, berbunyi; `J2K=KERNEL` |
| `j2_exc.py` | rekam crash proses user (register + tumpukan bersimbol); `J2K=KERNEL J2DSC=<slide cache>` (0 bila belum tahu) |

Mode QEMU: `--gdb` (berhenti di awal, tunggu gdb di :1234) atau `--extra=-s` (jalan bebas, gdb attach kapan saja; QEMU berhenti saat attach).
Catatan: `--extra -s` (dengan spasi) GAGAL di argparse; harus `--extra=-s`.
Membuat sysnames.json:
```python
import re,json
m={}
for l in open('kernel-src/xnu-4903.270.47/bsd/kern/syscalls.master'):
    mm=re.match(r'(\d+)\s+\S+\s+\S+\s+\{\s*[^}]*?\b(\w+)\s*\(',l)
    if mm: m[int(mm.group(1))]=mm.group(2)
json.dump(m,open('/tmp/x-gdb-m/sysnames.json','w'))
```
