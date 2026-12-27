#!/bin/bash
# Dijalankan dalam xnu/. Diagnostik: boot-arg j2_stderr=1 menyalin tulisan ke fd 2 (stderr) semua proses ke konsol kernel:
#   `j2se[pid] <teks>` (<=160 byte, baris baru -> spasi, maks 220 baris). j2_stderr=2 juga fd 1 (stdout). Berguna karena daemon launchd
#   mengarahkan stderr ke /dev/null, sedangkan pesan "libc++abi.dylib: terminating with uncaught exception ..." / NSLog / __assert_rtn
#   ditulis ke sana. j2_sepid=<pid> membatasi ke satu proses. Tanpa boot-arg: tak ada efek. Hanya MT6737T.
set -euo pipefail
python3 - <<'PY'
p = 'bsd/kern/sys_generic.c'
s = open(p).read()
anchor = """write_nocancel(struct proc *p, struct write_nocancel_args *uap, user_ssize_t *retval)
{
	struct fileproc *fp;
	int error;
	int fd = uap->fd;
	bool wrote_some = false;

"""
if 'j2-stderr' not in s:
    assert s.count(anchor) == 1, 'jangkar write_nocancel tidak unik/ada'
    new = anchor + r'''#if defined(ARM64_BOARD_CONFIG_MT6737T) /* j2-stderr */
	{
		static int j2_se = -1;
		static int j2_sen;
		static int j2_sepid = -1;
		if (j2_se < 0) {
			int v = 0;
			PE_parse_boot_argn("j2_stderr", &v, sizeof(v));
			j2_se = v > 0 ? v : 0;
			v = 0;
			PE_parse_boot_argn("j2_sepid", &v, sizeof(v));
			j2_sepid = v > 0 ? v : 0; /* j2_sepid=<pid>: hanya proses itu (batas 220 baris tak habis oleh daemon berisik) */
		}
		if (j2_se && (fd == 2 || (j2_se == 2 && fd == 1)) && uap->nbyte > 0 && j2_sen < 220 && (j2_sepid == 0 || p->p_pid == j2_sepid)) {
			char j2b[160];
			size_t j2n = uap->nbyte < sizeof(j2b) - 1 ? (size_t)uap->nbyte : sizeof(j2b) - 1;
			size_t j2i;
			int j2nonblank = 0;
			if (copyin(uap->cbuf, j2b, j2n) == 0) {
				for (j2i = 0; j2i < j2n; j2i++) {
					if (j2b[j2i] == '\n' || j2b[j2i] == '\r' || j2b[j2i] == '\t') {
						j2b[j2i] = ' ';
					} else if (j2b[j2i] != ' ') {
						j2nonblank = 1;
					}
				}
				j2b[j2n] = 0;
				if (j2nonblank) {
					j2_sen++;
					printf("j2se[%d] %s\n", p->p_pid, j2b);
				}
			}
		}
	}
#endif
'''
    s = s.replace(anchor, new, 1)
    if '#include <pexpert/pexpert.h>' not in s:
        s = s.replace('#include <sys/', '#include <pexpert/pexpert.h>\n#include <sys/', 1)
    open(p, 'w').write(s)
PY
grep -c 'j2-stderr' bsd/kern/sys_generic.c
