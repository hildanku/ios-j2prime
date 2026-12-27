#!/bin/bash
# Dijalankan dalam xnu/. xpcproxy (iOS 12) memanggil __mac_syscall("Sandbox", 4, {pid, buf, 0x400}) (diamati lewat gdb, sesi 6);
# tanpa kext Sandbox (closed source) kernel menjawab ENOPOLICY (0x67) dan xpcproxy keluar -> semua LaunchDaemon gagal start
# ("Service could not initialize", exit 78). Di sini panggilan policy "Sandbox" dijawab sukses: call 4 menulis string kosong ke buf,
# call lain (mis. 2 = sandbox_check) dijawab 0 = "diizinkan". PELONGGARAN KEAMANAN SENGAJA (tanpa sandbox), hanya MT6737T (ios-j2prime).
# Tata letak args call 4 (pid, ptr buf, ukuran) = hasil pengamatan gdb, bukan dokumen.
# CALL 2 (sandbox_check_by_audit_token dst; dibaca dari libsystem_sandbox `sandbox_check_common` di dyld cache): libsandbox menaruh pointer slot hasil di args[0]
# (slot = variabel stack TAK TERINISIALISASI), kernel Sandbox menulis 0=diizinkan / non-nol=ditolak ke slot itu, lalu userland mengembalikan (slot != 0).
# Stub lama hanya `return 0` -> slot berisi sampah stack -> launchd menolak lookup 'mach-lookup'/'mach-register' secara acak (BOOTSTRAP_NOT_PRIVILEGED 1100).
set -euo pipefail
python3 - <<'PY'
p = 'security/mac_base.c'
s = open(p).read()
anchor = '\tAUDIT_ARG(mac_string, target);\n'
assert s.count(anchor) == 1, 'jangkar __mac_syscall tidak unik'
new = anchor + '''#if defined(ARM64_BOARD_CONFIG_MT6737T)
\tif (strcmp(target, "Sandbox") == 0) {   /* j2-sandbox */
\t\tif (uap->call == 2 && proc_is64bit(p)) {   /* sandbox_check*(): hasil ditulis ke *(uint64_t *)args[0]; 0 = diizinkan */
\t\t\tuser_addr_t j2_res = 0;
\t\t\tuint64_t j2_allow = 0;
\t\t\tif (copyin(uap->arg, &j2_res, 8) == 0 && j2_res != 0) {
\t\t\t\t(void)copyout(&j2_allow, j2_res, 8);
\t\t\t}
\t\t}
\t\tif (uap->call == 4 && proc_is64bit(p)) {
\t\t\tuser_addr_t j2_buf = 0;
\t\t\tchar j2_zero = 0;
\t\t\tif (copyin(uap->arg + 8, &j2_buf, 8) == 0 && j2_buf != 0) {
\t\t\t\t(void)copyout(&j2_zero, j2_buf, 1);
\t\t\t}
\t\t}
\t\treturn 0;
\t}
#endif
'''
s = s.replace(anchor, new, 1)
open(p, 'w').write(s)
PY
grep -n "j2-sandbox" security/mac_base.c
