#!/bin/bash
# Dijalankan dalam xnu/. Diagnostik: boot-arg `j2_errtrace=<pid>` mencetak syscall BSD yang GAGAL (errno != 0, selain ERESTART/EJUSTRETURN)
# milik proses <pid> (mis. 1 = launchd): `j2err[pid] kode err a0 a1`. Dilaporkan hanya tiap kombinasi (kode,err) pada kemunculan ke-1 dan ke-2^n
# (supaya ring konsol 64 KB tidak penuh). Untuk melihat kenapa launchd tak men-spawn notifyd/cfprefsd (kegagalan sebelum posix_spawn).
# Tanpa boot-arg: tak ada efek (satu cek integer). Hanya MT6737T.
set -euo pipefail
python3 - <<'PY'
p = 'bsd/dev/arm/systemcalls.c'
s = open(p).read()
anchor = ('\terror = (*(callp->sy_call)) (proc, &uthread->uu_arg[0], &(uthread->uu_rval[0]));\n'
          '\tAUDIT_SYSCALL_EXIT(code, proc, uthread, error);\n')
if 'j2-errtrace' not in s:
    assert s.count(anchor) == 1, 'jangkar sy_call+AUDIT_SYSCALL_EXIT tidak unik/ada'
    new = anchor + r'''#if defined(ARM64_BOARD_CONFIG_MT6737T) /* j2-errtrace */
	{
		static int j2_ep = -1;
		static struct { int code; int err; unsigned cnt; } j2_tab[96];
		static int j2_ntab;
		if (j2_ep < 0) {
			int v = 0;
			PE_parse_boot_argn("j2_errtrace", &v, sizeof(v));
			j2_ep = v > 0 ? v : 0;
		}
		if (j2_ep && error != 0 && error != ERESTART && error != EJUSTRETURN && pid == j2_ep) {
			int i, found = -1;
			for (i = 0; i < j2_ntab; i++) {
				if (j2_tab[i].code == code && j2_tab[i].err == error) {
					found = i;
					break;
				}
			}
			if (found < 0 && j2_ntab < 96) {
				found = j2_ntab++;
				j2_tab[found].code = code;
				j2_tab[found].err = error;
				j2_tab[found].cnt = 0;
			}
			if (found >= 0) {
				unsigned c = ++j2_tab[found].cnt;
				if ((c & (c - 1)) == 0) {
					char j2p[72];
					size_t j2l = 0, j2i;
					extern int copyinstr(const user_addr_t uaddr, void *kaddr, size_t len, size_t *done);
					j2p[0] = 0;
					if (copyinstr((user_addr_t)uthread->uu_arg[0], j2p, sizeof(j2p), &j2l) != 0) {
						j2p[0] = 0;
					} else {
						for (j2i = 0; j2i + 1 < j2l; j2i++) {
							if (j2p[j2i] < 32 || j2p[j2i] > 126) {
								j2p[0] = 0;	/* bukan string cetak -> bukan path */
								break;
							}
						}
					}
					printf("j2err[%d] code=%d err=%d n=%u a0=%llx a1=%llx s=%s\n", pid, code, error, c,
					    (unsigned long long)uthread->uu_arg[0], (unsigned long long)uthread->uu_arg[1], j2p);
				}
			}
		}
	}
#endif
'''
    s = s.replace(anchor, new, 1)
    open(p, 'w').write(s)
PY
grep -c 'j2-errtrace' bsd/dev/arm/systemcalls.c
