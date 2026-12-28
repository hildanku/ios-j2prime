#!/bin/bash
# Dijalankan dalam xnu/. Boot-arg `j2_xpctrace=<pid>`: cetak pesan XPC-pipe (msgh_id 0x10000000 permintaan / 0x20000000 balasan) yang
# DIKIRIM proses <pid>, dan balasan dari launchd (pid 1) tepat setelah permintaan <pid>: `j2xpc[pengirim] nama id sz | untai-ASCII | hex awal`.
# Tujuan: lihat layanan Mach apa yang dicari SpringBoard (mis. com.apple.CARenderServer) dan balasan error launchd, tanpa gdb.
# Maks 160 baris. Tanpa boot-arg: tak ada efek. Hanya MT6737T.
set -euo pipefail
python3 - <<'PY'
p = 'osfmk/ipc/ipc_kmsg.c'
s = open(p).read()
anchor = '\tmach_msg_return_t error = MACH_MSG_SUCCESS;\n\tboolean_t kernel_reply = FALSE;\n\n\t/* Check if honor qlimit flag is set on thread. */\n'
if 'j2-xpctrace' not in s:
    assert s.count(anchor) == 1, 'jangkar ipc_kmsg_send tidak unik/ada'
    blk = r'''#if defined(ARM64_BOARD_CONFIG_MT6737T) /* j2-xpctrace */
	{
		static int j2_xt = -1;
		static int j2_xn;
		static int j2_xlast;
		if (j2_xt < 0) {
			uint32_t v = 0;
			PE_parse_boot_argn("j2_xpctrace", &v, sizeof(v));
			j2_xt = (int)v;
		}
		if (j2_xt > 0 && j2_xn < 160) {
			extern int proc_selfpid(void);
			extern int proc_selfname(char *, int);
			mach_msg_header_t *j2h = kmsg->ikm_header;
			int j2pid = proc_selfpid();
			if ((j2h->msgh_id == 0x10000000 || j2h->msgh_id == 0x20000000) &&
			    (j2pid == j2_xt || (j2pid == 1 && j2_xlast == j2_xt))) {
				char j2nm[32], j2s[150], j2x[72];
				uint32_t j2len = j2h->msgh_size > sizeof(*j2h) ? j2h->msgh_size - (uint32_t)sizeof(*j2h) : 0;
				const uint8_t *j2b = (const uint8_t *)(j2h + 1);
				uint32_t j2i, j2o = 0, j2run = 0;
				j2_xn++;
				j2_xlast = j2pid;
				proc_selfname(j2nm, sizeof(j2nm));
				j2s[0] = 0;
				for (j2i = 0; j2i < j2len && j2i < 700 && j2o < sizeof(j2s) - 20; j2i++) {
					if (j2b[j2i] >= 32 && j2b[j2i] < 127) {
						j2run++;
					} else {
						if (j2run >= 5) {
							uint32_t k = j2run > 48 ? 48 : j2run;
							if (j2o) {
								j2s[j2o++] = '|';
							}
							memcpy(j2s + j2o, j2b + j2i - j2run, k);
							j2o += k;
						}
						j2run = 0;
					}
				}
				j2s[j2o] = 0;
				j2x[0] = 0;
				for (j2i = 0; j2i < j2len && j2i < 32; j2i++) {
					static const char hx[] = "0123456789abcdef";
					j2x[2 * j2i] = hx[j2b[j2i] >> 4];
					j2x[2 * j2i + 1] = hx[j2b[j2i] & 15];
					j2x[2 * j2i + 2] = 0;
				}
				printf("j2xpc[%d] %s id=0x%x sz=%u | %s | %s\n", j2pid, j2nm, j2h->msgh_id, j2h->msgh_size, j2s, j2x);
			} else if (j2pid != 1) {
				j2_xlast = j2pid;
			}
		}
	}
#endif
'''
    s = s.replace(anchor, anchor + blk, 1)
    if '#include <pexpert/pexpert.h>' not in s:
        s = s.replace('#include <kern/kalloc.h>\n', '#include <kern/kalloc.h>\n#include <pexpert/pexpert.h>\n', 1)
        assert '#include <pexpert/pexpert.h>' in s, 'sisip include pexpert gagal'
    open(p, 'w').write(s)
PY
grep -c 'j2-xpctrace' osfmk/ipc/ipc_kmsg.c
