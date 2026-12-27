#!/bin/bash
# Dijalankan dalam xnu/. Diagnostik (butuh boot-arg `j2_exectrace=1`, sama dgn patch 2700): bila posix_spawn() GAGAL (errno != 0) cetak
# `j2spawn: FAIL pid=<pemanggil> err=<errno> path=<path> a1=<argv[1]>`. Untuk xpcproxy a1 = label layanan. Tujuan: membedakan
# 'launchd tak pernah mencoba men-spawn cfprefsd/notifyd/distnoted' dari 'posix_spawn gagal sebelum exec' (kegagalan sebelum
# exec_extract_strings tak terlihat oleh patch 2700). Implementasi: posix_spawn asli diganti nama j2_posix_spawn_real + pembungkus.
set -euo pipefail
python3 - <<'PY'
p = 'bsd/kern/kern_exec.c'
s = open(p).read()
old = 'int\nposix_spawn(proc_t ap, struct posix_spawn_args *uap, int32_t *retval)\n{\n'
if 'j2-spawnfail' not in s:
    assert s.count(old) == 1, 'jangkar posix_spawn tidak unik/ada'
    new = ('#if defined(ARM64_BOARD_CONFIG_MT6737T) /* j2-spawnfail */\n'
           'static int j2_posix_spawn_real(proc_t ap, struct posix_spawn_args *uap, int32_t *retval);\n'
           'int\n'
           'posix_spawn(proc_t ap, struct posix_spawn_args *uap, int32_t *retval)\n'
           '{\n'
           '\tstatic int j2_sf = -1;\n'
           '\tint r = j2_posix_spawn_real(ap, uap, retval);\n'
           '\tif (j2_sf < 0) {\n'
           '\t\tuint32_t v = 0;\n'
           '\t\tj2_sf = (PE_parse_boot_argn("j2_exectrace", &v, sizeof(v)) && v) ? 1 : 0;\n'
           '\t}\n'
           '\tif (j2_sf && r != 0) {\n'
           '\t\tchar path[64] = "?", a1[80] = "";\n'
           '\t\tuser_addr_t p1 = 0;\n'
           '\t\tsize_t len = 0;\n'
           '\t\t(void)copyinstr(uap->path, path, sizeof(path), &len);\n'
           '\t\tif (IS_64BIT_PROCESS(ap) && uap->argv != USER_ADDR_NULL &&\n'
           '\t\t    copyin(uap->argv + 8, &p1, sizeof(p1)) == 0 && p1 != 0) {\n'
           '\t\t\t(void)copyinstr(p1, a1, sizeof(a1), &len);\n'
           '\t\t}\n'
           '\t\tprintf("j2spawn: FAIL pid=%d err=%d path=%.60s a1=%.70s\\n", proc_pid(ap), r, path, a1);\n'
           '\t}\n'
           '\treturn r;\n'
           '}\n'
           'static int\n'
           'j2_posix_spawn_real(proc_t ap, struct posix_spawn_args *uap, int32_t *retval)\n'
           '{\n'
           '#else\n' + old + '#endif\n')
    s = s.replace(old, new, 1)
    open(p, 'w').write(s)
PY
grep -n -c 'j2-spawnfail' bsd/kern/kern_exec.c
