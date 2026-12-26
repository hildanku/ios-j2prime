#!/bin/bash
# Dijalankan dalam xnu/. dyld iOS 12 memanggil __mac_syscall("AMFI", 90, args)  (nama policy "AMFI", diamati lewat gdb) (amfi_check_dyld_policy_self);
# tanpa kext AMFI (closed source) panggilan itu gagal ENOPOLICY dan dyld berhenti ("amfi_check_dyld_policy_self() failed").
# Di sini dijawab langsung oleh kernel: semua bit "allow" menyala. PELONGGARAN KEAMANAN SENGAJA, hanya MT6737T (ios-j2prime).
# Tata letak args (diamati di QEMU/gdb, bukan dokumen): arg[0]=input_flags (u64), arg[1]=pointer ke output_flags (u64).
# Nilai bit output (1<<0..6: at_path, path_vars, custom_shared_cache, fallback_paths, print_vars, failed_insertion, interposing) dari ingatan, belum diverifikasi.
set -euo pipefail
python3 - <<'PY'
p = 'security/mac_base.c'
s = open(p).read()
anchor = '\tAUDIT_ARG(mac_string, target);\n\n\terror = ENOPOLICY;\n'
assert s.count(anchor) == 1, 'jangkar __mac_syscall tidak unik'
new = '''\tAUDIT_ARG(mac_string, target);
#if defined(ARM64_BOARD_CONFIG_MT6737T)
\tif ((strcmp(target, "AMFI") == 0 || strcmp(target, "AppleMobileFileIntegrity") == 0) && uap->call == 90) {   /* j2-amfi */
\t\tuint64_t j2_out = 0x7f;
\t\tuser_addr_t j2_outp = 0;
\t\tif (copyin(uap->arg + sizeof(uint64_t), &j2_outp, sizeof(j2_outp)) != 0 ||
\t\t    copyout(&j2_out, j2_outp, sizeof(j2_out)) != 0) {
\t\t\treturn EFAULT;
\t\t}
\t\treturn 0;
\t}
#endif

\terror = ENOPOLICY;
'''
s = s.replace(anchor, new, 1)
open(p, 'w').write(s)
PY
grep -n "j2-amfi" security/mac_base.c
