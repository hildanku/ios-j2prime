#!/bin/bash
# Dijalankan dalam xnu/ (SETELAH 1300 HFS, 3300). Dua hal utk volume HFS TANPA JURNAL yg dipasang rw dan dihentikan mendadak (reset WDT):
#  1. boot-arg j2_halt=<detik>: thread kernel menjalankan sync_internal() + vfs_unmountall() (volume ditandai bersih; BUKAN reboot_kernel) pada detik ke-<detik> sejak kernel mulai. Pakai j2_halt < j2_wdt supaya selesai sebelum kick WDT berhenti.
#     Tanpa ini HFS kotor: boot berikut menolak mount rw ('hfs_mounthfsplus: cannot mount dirty non-journaled volumes') dan runtime memuntahkan
#     'BlockMarkFreeInternal ... unallocated blocks' (bitmap alokasi tak ikut tertulis).
#  2. boot-arg j2_hfsdirty=1: izinkan mount rw volume kotor (DIAGNOSTIK; volume mungkin tak konsisten!). Default mati.
#  Berhenti lebih awal: tahan Home + Volume Down ~4 dtk (J2Input.cpp mengisi j2_halt_now) -> volume bersih -> WDT tak ditendang lagi -> TWRP.
# Hanya MT6737T. Idempoten.
set -euo pipefail
python3 - <<'PY'
import re
p = 'bsd/kern/bsd_init.c'
s = open(p).read()
if 'j2-halt' not in s:
    a1 = '\nvoid\nbsd_init(void)\n{\n'
    assert s.count(a1) == 1, 'jangkar bsd_init tidak unik'
    fn = r'''
#if defined(ARM64_BOARD_CONFIG_MT6737T) /* j2-halt */
extern int sync_internal(void);
extern void vfs_unmountall(void);
extern kern_return_t task_suspend_internal(task_t);
static int
j2_freeze_cb(proc_t p, void *arg)
{
	(void)arg;
	if (p != kernproc && p->task != NULL) {
		(void)task_suspend_internal(p->task);	/* bekukan: tanpa ini launchd SIGBUS saat vnode root dicabut -> panic 'initproc exited' sebelum unmount selesai (terbukti QEMU) */
	}
	return PROC_RETURNED;
}
static int j2_halt_event;
static void
j2_halt_thread(void *param, wait_result_t wr)
{
	uint32_t sec = 0;
	uint64_t ns = 0;
	(void)param;
	(void)wr;
	PE_parse_boot_argn("j2_halt", &sec, sizeof(sec));
	if (!sec) {
		thread_terminate_self();
	}
	for (;;) {
		absolutetime_to_nanoseconds(mach_absolute_time(), &ns);
		if (ns / 1000000000ull >= sec || j2_halt_now) {
			break;
		}
		assert_wait_timeout((event_t)&j2_halt_event, THREAD_UNINT, 1000, NSEC_PER_MSEC);
		thread_block(THREAD_CONTINUE_NULL);
	}
	printf("j2halt: sync + unmount dimulai (t=%llu s)\n", (unsigned long long)(ns / 1000000000ull));
	/* TIDAK memakai reboot_kernel(): proc_shutdown membuat launchd keluar -> 'initproc exited' panic SEBELUM sync/unmount (terbukti di QEMU).
	 * Cukup: flush semua buffer (sync_internal) lalu vfs_unmountall (MNT_FORCE, termasuk root) -> HFS menulis VH dgn flag 'unmounted'. */
	(void)sync_internal();
	printf("j2halt: sync selesai\n");
	proc_iterate(PROC_ALLPROCLIST, j2_freeze_cb, NULL, NULL, NULL);
	printf("j2halt: semua tugas dibekukan\n");
	(void)sync_internal();
	vfs_unmountall();
	printf("j2halt: unmount selesai (volume bersih)\n");
	j2_halt_done = 1;
	thread_terminate_self();
}
#endif
'''
    s = s.replace(a1, fn + a1, 1)
    a2 = '\t\tbsd_init_kprintf("calling setconf\\n");\n\t\tsetconf();\n'
    assert s.count(a2) == 1, 'jangkar setconf tidak unik'
    st = '''#if defined(ARM64_BOARD_CONFIG_MT6737T) /* j2-halt */
		{
			static int j2_halt_started;
			if (!j2_halt_started) {
				thread_t j2_halt_th;
				j2_halt_started = 1;
				if (kernel_thread_start((thread_continue_t)j2_halt_thread, NULL, &j2_halt_th) == KERN_SUCCESS) {
					thread_deallocate(j2_halt_th);
				}
			}
		}
#endif
'''
    s = s.replace(a2, st + a2, 1)
    open(p, 'w').write(s)

p = 'bsd/hfs/core/hfs_vfsutils.c'
s = open(p).read()
if 'j2_hfs_allow_dirty' not in s:
    pat = re.compile(r'(if \(\(hfsmp->hfs_flags & HFS_READ_ONLY\) == 0 && hfsmp->jnl == NULL &&\s*\(SWAP_BE32\(vhp->attributes\) & kHFSVolumeUnmountedMask\) == 0)\) \{')
    assert len(pat.findall(s)) == 1, 'jangkar mount dirty hfs_vfsutils.c tidak unik/ada'
    s = pat.sub(lambda m: m.group(1) + ' && !j2_hfs_allow_dirty()) {', s, count=1)
    # sisipkan pembantu sebelum fungsi pertama yg memakai syarat itu: taruh di awal berkas setelah #include terakhir di 60 baris pertama
    helper = '''
/* j2-halt: boot-arg j2_hfsdirty=1 mengizinkan mount rw volume kotor (diagnostik) */
#include <pexpert/pexpert.h>
static int
j2_hfs_allow_dirty(void)
{
	static int v = -1;
	if (v < 0) {
		uint32_t a = 0;
		PE_parse_boot_argn("j2_hfsdirty", &a, sizeof(a));
		v = a ? 1 : 0;
	}
	return v;
}
'''
    m = None
    head = s[:s.index('\n', s.find('\n', 0) + 1)] if False else s
    for mm_ in re.finditer(r'^#include .*\n', s, re.M):
        if s.count('\n', 0, mm_.start()) > 120:   # hanya blok #include di awal berkas
            break
        m = mm_
    assert m, 'tak ada #include di awal hfs_vfsutils.c'
    s = s[:m.end()] + helper + s[m.end():]
    open(p, 'w').write(s)
PY
grep -c 'j2-halt' bsd/kern/bsd_init.c bsd/hfs/core/hfs_vfsutils.c 2>/dev/null
