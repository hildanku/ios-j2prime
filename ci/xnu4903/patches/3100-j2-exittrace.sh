#!/bin/bash
# Dijalankan dalam xnu/. Diagnostik: boot-arg j2_exittrace=1 mencetak tiap proses yang keluar: `j2exit[pid] comm xstat=0x..` (xstat = (kode<<8)|sinyal;
# mis. 0x0b = SIGSEGV, 0x06 = SIGABRT, 0x700 = exit(7)). Pengganti pesan launchd "Service exited due to ..." yang tak sampai ke konsol saat syslogd hidup,
# dan tak butuh ReportCrash. Tanpa boot-arg: tak ada efek. Hanya MT6737T.
set -euo pipefail
python3 - <<'PY'
p = 'bsd/kern/kern_exit.c'
s = open(p).read()
anchor = '\tpid = p->p_pid;\n\texitval = p->p_xstat;\n'
if 'j2-exittrace' not in s:
    assert s.count(anchor) == 1, 'jangkar proc_exit tidak unik/ada'
    new = anchor + '''#if defined(ARM64_BOARD_CONFIG_MT6737T) /* j2-exittrace */
	{
		static int j2_xt = -1;
		if (j2_xt < 0) {
			int v = 0;
			PE_parse_boot_argn("j2_exittrace", &v, sizeof(v));
			j2_xt = v ? 1 : 0;
		}
		if (j2_xt) {
			printf("j2exit[%d] %s ppid=%d xstat=0x%x\\n", pid, p->p_comm, p->p_ppid, exitval);
		}
	}
#endif
'''
    s = s.replace(anchor, new, 1)
    open(p, 'w').write(s)
PY
grep -c 'j2-exittrace' bsd/kern/kern_exit.c
