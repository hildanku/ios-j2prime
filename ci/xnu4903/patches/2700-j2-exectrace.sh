#!/bin/bash
# Dijalankan dalam xnu/. Diagnostik: dengan boot-arg `j2_exectrace=1`, tiap exec mencetak `j2exec[pid]: argv0 argv1` setelah
# argv diekstrak (exec_extract_strings). Untuk xpcproxy argv1 = label layanan launchd. Menggantikan jejak gdb (lambat, ~70 exec/330 dtk
# dan terpotong) supaya terlihat apakah launchd pernah men-spawn cfprefsd/notifyd/distnoted. Tanpa boot-arg: tak ada efek. Hanya MT6737T.
set -euo pipefail
python3 - <<'PY'
p = 'bsd/kern/kern_exec.c'
s = open(p).read()
anchor = ('\terror = exec_extract_strings(imgp);\n\tif (error) {\n\t\tgoto bad;\n\t}\n')
assert s.count(anchor) == 1, 'jangkar exec_extract_strings tidak unik/ada'
if 'j2-exectrace' not in s:
    add = ('#if defined(ARM64_BOARD_CONFIG_MT6737T) /* j2-exectrace */\n'
           '\t{\n'
           '\t\tstatic int j2_et = -1;\n'
           '\t\tif (j2_et < 0) {\n'
           '\t\t\tuint32_t v = 0;\n'
           '\t\t\tj2_et = (PE_parse_boot_argn("j2_exectrace", &v, sizeof(v)) && v) ? 1 : 0;\n'
           '\t\t}\n'
           '\t\tif (j2_et && imgp->ip_startargv != NULL && imgp->ip_argc > 0) {\n'
           '\t\t\tconst char *a0 = imgp->ip_startargv;\n'
           '\t\t\tconst char *e = imgp->ip_endargv;\n'
           '\t\t\tconst char *a1 = "";\n'
           '\t\t\tconst char *q = a0;\n'
           '\t\t\twhile (q < e && *q) {\n'
           '\t\t\t\tq++;\n'
           '\t\t\t}\n'
           '\t\t\tif (imgp->ip_argc > 1 && q + 1 < e) {\n'
           '\t\t\t\ta1 = q + 1;\n'
           '\t\t\t}\n'
           '\t\t\tprintf("j2exec[%d]: %.60s %.80s\\n", proc_pid(vfs_context_proc(imgp->ip_vfs_context)), a0, a1);\n'
           '\t\t}\n'
           '\t}\n'
           '#endif\n')
    s = s.replace(anchor, anchor + add, 1)
    open(p, 'w').write(s)
PY
grep -n -A3 'j2-exectrace' bsd/kern/kern_exec.c | head -8
