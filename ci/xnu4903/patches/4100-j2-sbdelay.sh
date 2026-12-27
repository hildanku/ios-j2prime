#!/bin/bash
# Dijalankan dalam xnu/. Boot-arg `j2_sbgate=<detik>`: setelah exec xpcproxy -> com.apple.SpringBoard, TASK-nya DIBEKUKAN (task_suspend_internal)
# sampai (a) backboardd memanggil SwapEnd pertama pada IOMobileFramebuffer (J2Display.cpp memanggil j2_sb_release()), atau
# (b) <detik> berlalu (pengaman). Versi pertama (tidur di exec) membekukan launchd sendiri karena posix_spawn menunggu exec -> backboardd malah
# ikut tertunda [observasi QEMU 2026-12-28]. Alasan: SpringBoard abort `[CADisplay mainDisplay]` nil; dugaan [belum terbukti] ia bertanya ke
# render server sebelum backboardd siap. Tanpa boot-arg: tak ada efek. Hanya MT6737T. Butuh patch 2700 (jangkar j2exec printf).
set -euo pipefail
python3 - <<'PY'
p = 'bsd/kern/kern_exec.c'
s = open(p).read()
anchor = '\t\t\tprintf("j2exec[%d]: %.60s %.80s\\n", proc_pid(vfs_context_proc(imgp->ip_vfs_context)), a0, a1);\n\t\t}\n\t}\n#endif\n'
if 'j2-sbgate' not in s:
    assert s.count(anchor) == 1, 'jangkar j2-exectrace tidak unik/ada (patch 2700 harus jalan dulu)'
    add = ('#if defined(ARM64_BOARD_CONFIG_MT6737T) /* j2-sbgate */\n'
           '\t{\n'
           '\t\tstatic int j2_sbg = -1;\n'
           '\t\tif (j2_sbg < 0) {\n'
           '\t\t\tuint32_t v = 0;\n'
           '\t\t\tPE_parse_boot_argn("j2_sbgate", &v, sizeof(v));\n'
           '\t\t\tj2_sbg = (int)v;\n'
           '\t\t}\n'
           '\t\tif (j2_sbg > 0 && j2_sb_pid == 0 && imgp->ip_startargv != NULL && imgp->ip_argc > 1) {\n'
           '\t\t\tconst char *e = imgp->ip_endargv;\n'
           '\t\t\tconst char *q = imgp->ip_startargv;\n'
           '\t\t\twhile (q < e && *q) {\n'
           '\t\t\t\tq++;\n'
           '\t\t\t}\n'
           '\t\t\tif (q + 1 < e && strncmp(q + 1, "com.apple.SpringBoard", 21) == 0 && (q + 1)[21] == 0) {\n'
           '\t\t\t\tuint64_t dl;\n'
           '\t\t\t\tj2_sb_pid = proc_pid(vfs_context_proc(imgp->ip_vfs_context));\n'
           '\t\t\t\tj2_sb_state = 0;\n'
           '\t\t\t\tj2_sb_max = j2_sbg;\n'
           '\t\t\t\tif (j2_sb_call == NULL) {\n'
           '\t\t\t\t\tj2_sb_call = thread_call_allocate((thread_call_func_t)j2_sb_timeout, NULL);\n'
           '\t\t\t\t}\n'
           '\t\t\t\tclock_interval_to_deadline(1, NSEC_PER_SEC, &dl);\n'
           '\t\t\t\tthread_call_enter_delayed(j2_sb_call, dl);\n'
           '\t\t\t\tprintf("j2sbgate: SpringBoard akan dibekukan 1 dtk setelah exec (maks %d dtk, atau sampai notifikasi IOMFB)\\n", j2_sbg);\n'
           '\t\t\t}\n'
           '\t\t}\n'
           '\t}\n'
           '#endif\n')
    s = s.replace(anchor, anchor + add, 1)
    decl_anchor = 'static int exec_activate_image(struct image_params *imgp);\n'
    assert s.count(decl_anchor) == 1, 'jangkar decl exec_activate_image tidak unik/ada'
    glob = ('#if defined(ARM64_BOARD_CONFIG_MT6737T) /* j2-sbgate */\n'
            'static task_t j2_sb_task;\n'
            'static thread_call_t j2_sb_call;\n'
            'static volatile int j2_sb_state;\n'
            'static int j2_sb_pid;\n'
            'static int j2_sb_max;\n'
            'void j2_sb_release(void);\n'
            'void\n'
            'j2_sb_release(void)\n'
            '{\n'
            '\ttask_t t = j2_sb_task;\n'
            '\tif (t != NULL && OSCompareAndSwapPtr(t, NULL, (void * volatile *)&j2_sb_task)) {\n'
            '\t\tif (j2_sb_state == 1) {\n'
            '\t\t\ttask_resume_internal(t);\n'
            '\t\t\tprintf("j2sbgate: SpringBoard dilepas\\n");\n'
            '\t\t}\n'
            '\t\tj2_sb_state = 2;\n'
            '\t\ttask_deallocate(t);\n'
            '\t}\n'
            '}\n'
            'static void\n'
            'j2_sb_timeout(__unused thread_call_param_t p0, __unused thread_call_param_t p1)\n'
            '{\n'
            '\tif (j2_sb_state == 0) {\n'
            '\t\tproc_t p = proc_find(j2_sb_pid);\n'
            '\t\tif (p != PROC_NULL) {\n'
            '\t\t\tuint64_t dl;\n'
            '\t\t\ttask_t t = p->task;\n'
            '\t\t\ttask_reference(t);\n'
            '\t\t\tj2_sb_task = t;\n'
            '\t\t\ttask_suspend_internal(t);\n'
            '\t\t\tj2_sb_state = 1;\n'
            '\t\t\tprintf("j2sbgate: SpringBoard (pid %d) dibekukan\\n", j2_sb_pid);\n'
            '\t\t\tclock_interval_to_deadline((uint32_t)j2_sb_max, NSEC_PER_SEC, &dl);\n'
            '\t\t\tthread_call_enter_delayed(j2_sb_call, dl);\n'
            '\t\t\tproc_rele(p);\n'
            '\t\t\treturn;\n'
            '\t\t}\n'
            '\t}\n'
            '\tj2_sb_release();\n'
            '}\n'
            '#endif\n')
    s = s.replace(decl_anchor, decl_anchor + glob, 1)
    inc = '#include <pexpert/pexpert.h>\n'
    assert inc in s
    s = s.replace(inc, inc + '#include <kern/thread_call.h> /* j2-sbgate */\n#include <kern/clock.h>\n#include <libkern/OSAtomic.h>\n', 1)
    open(p, 'w').write(s)
PY
grep -c 'j2-sbgate' bsd/kern/kern_exec.c
