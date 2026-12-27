#!/bin/bash
# Dijalankan dalam xnu/. Boot-arg j2_sigtrace=1: tiap exception_triage_thread (crash proses user: SIGSEGV/SIGABRT/SIGTRAP... ->
# EXC_BAD_ACCESS / EXC_CRASH / ...) mencetak `j2sig[pid] nama exc=.. code=.. pc lr sp far esr x0..x2` dan rantai frame (fp: pc,lr)
# sampai 14 tingkat, lalu `j2sigbt`. Alasan: ReportCrash tak menulis .ips utk SpringBoard/CommCenter di HP; ini jalan tanpa gdb.
# Simbolisasi offline: alamat user + peta muat (`scripts/ips_sym_j2.py`/dyld cache; slide cache dicari dgn mencocokkan byte kode).
# Maks 60 kejadian. Tanpa boot-arg: tak ada efek. Hanya MT6737T.
set -euo pipefail
python3 - <<'PY'
p = 'osfmk/kern/exception.c'
s = open(p).read()
anchor = '\tassert(exception != EXC_RPC_ALERT);\n\n\t/*\n\t * If this behavior has been requested by the the kernel'
if 'j2-sigtrace' not in s:
    assert s.count(anchor) == 1, 'jangkar exception_triage_thread tidak unik/ada'
    blk = r'''#if defined(ARM64_BOARD_CONFIG_MT6737T) /* j2-sigtrace */
	{
		static int j2_st = -1;
		static int j2_stn;
		if (j2_st < 0) {
			uint32_t v = 0;
			PE_parse_boot_argn("j2_sigtrace", &v, sizeof(v));
			j2_st = v ? 1 : 0;
		}
		if (j2_st && j2_stn < 60 && thread == current_thread()) {
			extern int proc_selfname(char *, int);
			extern int proc_selfpid(void);
			extern struct arm_saved_state *get_user_regs(thread_t);
			char j2nm[32];
			struct arm_saved_state *j2ss = get_user_regs(thread);
			j2_stn++;
			proc_selfname(j2nm, sizeof(j2nm));
			if (j2ss != NULL && is_saved_state64(j2ss)) {
				arm_saved_state64_t *j2r = saved_state64(j2ss);
				uint64_t j2fp = j2r->fp;
				printf("j2sig[%d] %s exc=%d code=0x%llx,0x%llx pc=0x%llx lr=0x%llx sp=0x%llx far=0x%llx esr=0x%x x0=0x%llx x1=0x%llx x2=0x%llx\n",
				    proc_selfpid(), j2nm, (int)exception, codeCnt > 0 ? (unsigned long long)code[0] : 0ULL,
				    codeCnt > 1 ? (unsigned long long)code[1] : 0ULL, j2r->pc, j2r->lr, j2r->sp, j2r->far, j2r->esr,
				    j2r->x[0], j2r->x[1], j2r->x[2]);
				for (int j2i = 0; j2i < 14 && j2fp != 0 && (j2fp & 7) == 0; j2i++) {
					uint64_t j2fr[2];
					if (copyin((user_addr_t)j2fp, (void *)j2fr, sizeof(j2fr)) != 0) {
						break;
					}
					printf("j2sigbt[%d] %d fp=0x%llx lr=0x%llx\n", proc_selfpid(), j2i, j2fp, j2fr[1]);
					if (j2fr[0] <= j2fp) {
						break;
					}
					j2fp = j2fr[0];
				}
			} else {
				printf("j2sig[%d] %s exc=%d (tanpa saved state 64)\n", proc_selfpid(), j2nm, (int)exception);
			}
		}
	}
#endif
'''
    new = '\tassert(exception != EXC_RPC_ALERT);\n\n' + blk + '\n\t/*\n\t * If this behavior has been requested by the the kernel'
    s = s.replace(anchor, new, 1)
    open(p, 'w').write(s)
PY
grep -n 'j2-sigtrace' osfmk/kern/exception.c
