#!/bin/bash
# Dijalankan dalam xnu/. Diagnostik: boot-arg j2_systrace=1 mencetak "sys[pid] kode arg0 arg1" untuk setiap syscall BSD ke konsol (ramoops).
# Menggantikan pelacakan gdb yang sangat lambat (~1,5 dtk per syscall). Tanpa boot-arg tak ada efek (satu cek integer).
set -euo pipefail
python3 - <<'PY'
p = 'bsd/dev/arm/systemcalls.c'
s = open(p).read()
anchor = """	uthread->uu_flag |= UT_NOTCANCELPT;
	uthread->syscall_code = code;
"""
assert s.count(anchor) == 1, 'jangkar unix_syscall berubah'
new = """#if defined(ARM64_BOARD_CONFIG_MT6737T) /* j2-systrace */
	{
		static int j2_tr = -1;
		if (j2_tr < 0) {
			int v = 0;
			PE_parse_boot_argn("j2_systrace", &v, sizeof(v));
			j2_tr = v ? 1 : 0;
		}
		if (j2_tr) {
			printf("sys[%d] %d %llx %llx\\n", proc ? proc->p_pid : -1, code,
			    (unsigned long long)uthread->uu_arg[0], (unsigned long long)uthread->uu_arg[1]);
		}
	}
#endif

""" + anchor
s = s.replace(anchor, new, 1)
if '#include <pexpert/pexpert.h>' not in s:
    s = s.replace('#include <sys/', '#include <pexpert/pexpert.h>\n#include <sys/', 1)
open(p, 'w').write(s)
PY
grep -n -B1 -A12 "j2-systrace" bsd/dev/arm/systemcalls.c | head -24
