#!/bin/bash
# Dijalankan dalam xnu/. Boot-arg `j2_sbdelay=<detik>`: tunda exec xpcproxy untuk label com.apple.SpringBoard sebanyak <detik> detik.
# Alasan [observasi]: SpringBoard (pid 42) di-exec SEBELUM backboardd (pid 46) dan abort `[CADisplay mainDisplay]` nil; dugaan
# [belum terbukti] SpringBoard bertanya ke render server sebelum backboardd mendaftarkan display (iOS asli: backboardd lebih dulu cepat).
# Tanpa boot-arg: tak ada efek. Hanya MT6737T. Butuh patch 2700 (jangkar exec_extract_strings).
set -euo pipefail
python3 - <<'PY'
p = 'bsd/kern/kern_exec.c'
s = open(p).read()
anchor = '\t\t\tprintf("j2exec[%d]: %.60s %.80s\\n", proc_pid(vfs_context_proc(imgp->ip_vfs_context)), a0, a1);\n\t\t}\n\t}\n#endif\n'
if 'j2-sbdelay' not in s:
    assert s.count(anchor) == 1, 'jangkar j2-exectrace tidak unik/ada (patch 2700 harus jalan dulu)'
    add = ('#if defined(ARM64_BOARD_CONFIG_MT6737T) /* j2-sbdelay */\n'
           '\t{\n'
           '\t\tstatic int j2_sbd = -1;\n'
           '\t\tif (j2_sbd < 0) {\n'
           '\t\t\tuint32_t v = 0;\n'
           '\t\t\tPE_parse_boot_argn("j2_sbdelay", &v, sizeof(v));\n'
           '\t\t\tj2_sbd = (int)v;\n'
           '\t\t}\n'
           '\t\tif (j2_sbd > 0 && imgp->ip_startargv != NULL && imgp->ip_argc > 1) {\n'
           '\t\t\tconst char *e = imgp->ip_endargv;\n'
           '\t\t\tconst char *q = imgp->ip_startargv;\n'
           '\t\t\twhile (q < e && *q) {\n'
           '\t\t\t\tq++;\n'
           '\t\t\t}\n'
           '\t\t\tif (q + 1 < e && strncmp(q + 1, "com.apple.SpringBoard", 21) == 0 && (q + 1)[21] == 0) {\n'
           '\t\t\t\textern void delay_for_interval(uint32_t, uint32_t);\n'
           '\t\t\t\tprintf("j2sbdelay: menunda SpringBoard %d dtk\\n", j2_sbd);\n'
           '\t\t\t\tdelay_for_interval((uint32_t)j2_sbd, 1000 * 1000 * 1000);\n'
           '\t\t\t\tprintf("j2sbdelay: lanjut\\n");\n'
           '\t\t\t}\n'
           '\t\t}\n'
           '\t}\n'
           '#endif\n')
    s = s.replace(anchor, anchor + add, 1)
    open(p, 'w').write(s)
PY
grep -c 'j2-sbdelay' bsd/kern/kern_exec.c
