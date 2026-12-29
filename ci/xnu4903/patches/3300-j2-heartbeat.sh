#!/bin/bash
# Dijalankan dalam xnu/. Bukti tick timer/interupsi di perangkat keras: sebelum bsd_init menunggu perangkat root, jalankan thread kernel yang
# tidur 2 dtk dgn assert_wait_timeout (DIBANGUNKAN OLEH INTERUPSI TIMER) lalu mencetak `j2hb[i] t=<ms>` (maks 90 kali). Jika timer/GIC asli
# bermasalah, thread tak pernah bangun -> hanya j2hb[0] yg muncul. Boot-arg j2_hb=0 mematikan. Hanya MT6737T.
set -euo pipefail
python3 - <<'PY'
p = 'bsd/kern/bsd_init.c'
s = open(p).read()
if 'j2-heartbeat' not in s:
    a1 = '\nvoid\nbsd_init(void)\n{\n'
    assert s.count(a1) == 1, 'jangkar bsd_init tidak unik'
    fn = r'''
#if defined(ARM64_BOARD_CONFIG_MT6737T) /* j2-heartbeat */
extern uint64_t mach_absolute_time(void);
extern void thread_terminate_self(void);   /* di thread.h hanya utk MACH_KERNEL_PRIVATE */
extern vm_offset_t ml_io_map(vm_offset_t phys_addr, vm_size_t size);
static int j2_hb_event;
extern volatile uint32_t j2_halt_now, j2_halt_done;
volatile uint32_t j2_halt_now, j2_halt_done;	/* 1 = akhiri uji sekarang (tombol, J2Input.cpp) / 1 = volume sudah bersih */
static void
j2_hb_thread(void *param, wait_result_t wr)
{
	int i, v = 1;
	uint32_t wdt = 0;
	volatile uint8_t *rgu = NULL;
	(void)param;
	(void)wr;
	PE_parse_boot_argn("j2_hb", &v, sizeof(v));
	/* j2_wdt=<detik>: tendang TOPRGU (tulis 0x1971 ke RGU+0x08, nilai terbukti di loader) tiap 2 dtk selama <detik> dtk pertama,
	 * LALU berhenti sehingga WDT mereset HP kembali ke loader/TWRP. Default 0 = tak menyentuh RGU (QEMU tak punya RGU -> data abort). */
	PE_parse_boot_argn("j2_wdt", &wdt, sizeof(wdt));
	if (wdt) {
		rgu = (volatile uint8_t *)ml_io_map(0x10212000UL, 0x1000UL);
		printf("j2hb: kick WDT aktif selama %u dtk (rgu=%s)\n", wdt, rgu ? "ok" : "GAGAL");
	}
	for (i = 0; v && i < (wdt ? 100000 : 90); i++) {
		uint64_t ns;
		absolutetime_to_nanoseconds(mach_absolute_time(), &ns);
		if (i < 90 || !(i % 30)) {
			printf("j2hb[%d] t=%llu ms\n", i, (unsigned long long)(ns / 1000000ull));
		}
		if (rgu && !(j2_halt_now && j2_halt_done) && (uint32_t)(i * 2) < wdt) {
			*(volatile uint32_t *)(rgu + 0x08) = 0x1971;
		}
		assert_wait_timeout((event_t)&j2_hb_event, THREAD_UNINT, 2000, NSEC_PER_MSEC);
		thread_block(THREAD_CONTINUE_NULL);
	}
	thread_terminate_self();
}
#endif
'''
    s = s.replace(a1, fn + a1, 1)
    a2 = '\t\tbsd_init_kprintf("calling setconf\\n");\n\t\tsetconf();\n'
    assert s.count(a2) == 1, 'jangkar setconf tidak unik'
    st = '''#if defined(ARM64_BOARD_CONFIG_MT6737T) /* j2-heartbeat */
		{
			static int j2_hb_started;
			if (!j2_hb_started) {
				thread_t j2_hb_th;
				j2_hb_started = 1;
				if (kernel_thread_start((thread_continue_t)j2_hb_thread, NULL, &j2_hb_th) == KERN_SUCCESS) {
					thread_deallocate(j2_hb_th);
				}
			}
		}
#endif
'''
    s = s.replace(a2, st + a2, 1)
    open(p, 'w').write(s)
PY
grep -c 'j2-heartbeat' bsd/kern/bsd_init.c
