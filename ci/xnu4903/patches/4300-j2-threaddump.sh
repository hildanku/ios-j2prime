#!/bin/bash
# Dijalankan dalam xnu/ (SETELAH 3700). Boot-arg `j2_threaddump=<detik>`: pada detik itu sejak kernel mulai, cetak untuk proses
# SpringBoard, backboardd, containermanagerd, com.apple.datamigrator (nama proses, p_comm 16 huruf) tiap thread: `j2td[pid] tid state wait_event
# pc lr sp fp` + rantai frame fp (<=10) yang dibaca lewat vm_map_read_user. Tujuan: tahu SpringBoard/backboardd MENUNGGU apa (stackshot tanpa
# ReportCrash). Simbolisasi offline: slide cache dicari dgn mencocokkan pc blok mach_msg_trap. Tanpa boot-arg: tak ada efek. Hanya MT6737T.
set -euo pipefail
python3 - <<'PY'
p = 'bsd/kern/bsd_init.c'
s = open(p).read()
if 'j2-threaddump' not in s:
    a1 = '\nvoid\nbsd_init(void)\n{\n'
    assert s.count(a1) == 1, 'jangkar bsd_init tidak unik'
    fn = r'''
#if defined(ARM64_BOARD_CONFIG_MT6737T) /* j2-threaddump */
extern void j2_td_task(task_t, int, const char *);
static int
j2_td_cb(proc_t p, void *arg)
{
	static const char *names[] = { "SpringBoard", "backboardd", "containermanage", "com.apple.datam", "mediaserverd", "com.apple.migrat", "lsd", "accountsd", "installcoordinat", NULL };
	static const char *brief[] = { "SpringBoard", "lsd", "com.apple.datam", "com.apple.migrat", NULL };
	int i, hit = 0;
	const char **tab = (arg != NULL) ? brief : names;     /* arg != NULL: dump ulang ringkas (hanya proses migrasi) */
	for (i = 0; tab[i] != NULL; i++) {
		/* "lsd" harus tepat (bukan lsdiconservice) */
		if (strncmp(p->p_comm, tab[i], strlen(tab[i])) == 0 && (strcmp(tab[i], "lsd") != 0 || p->p_comm[3] == 0)) {
			hit = 1;
		}
	}
	if (!hit || p->task == NULL) {
		return PROC_RETURNED;
	}
	j2_td_task(p->task, p->p_pid, p->p_comm);
	return PROC_RETURNED;
}
static int j2_td_event;
static void
j2_td_thread(void *param, wait_result_t wr)
{
	uint32_t sec = 0;
	uint64_t ns = 0;
	(void)param;
	(void)wr;
	PE_parse_boot_argn("j2_threaddump", &sec, sizeof(sec));
	if (!sec) {
		thread_terminate_self();
	}
	for (;;) {
		absolutetime_to_nanoseconds(mach_absolute_time(), &ns);
		if (ns / 1000000000ull >= sec) {
			break;
		}
		assert_wait_timeout((event_t)&j2_td_event, THREAD_UNINT, 1000, NSEC_PER_MSEC);
		thread_block(THREAD_CONTINUE_NULL);
	}
	printf("j2td: dump thread (t=%llu s)\n", (unsigned long long)(ns / 1000000000ull));
	proc_iterate(PROC_ALLPROCLIST, j2_td_cb, NULL, NULL, NULL);
	printf("j2td: selesai\n");
	{
		uint32_t every = 0, next;
		PE_parse_boot_argn("j2_tdevery", &every, sizeof(every));      /* dump ulang ringkas tiap N detik (log 64 KB terbatas) */
		for (next = sec + every; every != 0 && next < 100000; next += every) {
			for (;;) {
				absolutetime_to_nanoseconds(mach_absolute_time(), &ns);
				if (ns / 1000000000ull >= next) {
					break;
				}
				assert_wait_timeout((event_t)&j2_td_event, THREAD_UNINT, 1000, NSEC_PER_MSEC);
				thread_block(THREAD_CONTINUE_NULL);
			}
			printf("j2td: ulang (t=%llu s)\n", (unsigned long long)(ns / 1000000000ull));
			proc_iterate(PROC_ALLPROCLIST, j2_td_cb, (void *)&j2_td_event, NULL, NULL);
		}
	}
	thread_terminate_self();
}
#endif
'''
    s = s.replace(a1, fn + a1, 1)
    a2 = '\t\tbsd_init_kprintf("calling setconf\\n");\n\t\tsetconf();\n'
    assert s.count(a2) == 1, 'jangkar setconf tidak unik'
    st = '''#if defined(ARM64_BOARD_CONFIG_MT6737T) /* j2-threaddump */
		{
			static int j2_td_started;
			if (!j2_td_started) {
				thread_t j2_td_th;
				j2_td_started = 1;
				if (kernel_thread_start((thread_continue_t)j2_td_thread, NULL, &j2_td_th) == KERN_SUCCESS) {
					thread_deallocate(j2_td_th);
				}
			}
		}
#endif
'''
    s = s.replace(a2, st + a2, 1)
    open(p, 'w').write(s)

p = 'osfmk/kern/exception.c'
s = open(p).read()
if 'j2-threaddump' not in s:
    fn = r'''
#if defined(ARM64_BOARD_CONFIG_MT6737T) /* j2-threaddump */
extern struct arm_saved_state *get_user_regs(thread_t);
extern kern_return_t vm_map_read_user(vm_map_t, vm_map_address_t, void *, vm_size_t);
void j2_td_task(task_t t, int pid, const char *comm);
void
j2_td_task(task_t t, int pid, const char *comm)
{
	thread_t th;
	int n = 0;
	task_lock(t);
	queue_iterate(&t->threads, th, thread_t, task_threads) {
		struct arm_saved_state *ss = get_user_regs(th);
		printf("j2td[%d] %s thr=%llu state=0x%x ev=0x%llx", pid, comm, (unsigned long long)th->thread_id, (unsigned)th->state,
		    (unsigned long long)th->wait_event);
		if (ss != NULL && is_saved_state64(ss)) {
			arm_saved_state64_t *r = saved_state64(ss);
			uint64_t fp = r->fp;
			printf(" pc=0x%llx lr=0x%llx sp=0x%llx fp=0x%llx\n", r->pc, r->lr, r->sp, r->fp);
			for (int k = 0; k < 10 && fp != 0 && (fp & 7) == 0; k++) {
				uint64_t fr[2];
				if (vm_map_read_user(t->map, (vm_map_address_t)fp, fr, sizeof(fr)) != KERN_SUCCESS) {
					break;
				}
				printf("j2tdbt[%d] %llu %d lr=0x%llx\n", pid, (unsigned long long)th->thread_id, k, fr[1]);
				if (fr[0] <= fp) {
					break;
				}
				fp = fr[0];
			}
		} else {
			printf(" (tanpa saved state 64)\n");
		}
		if (++n >= 24) {
			break;
		}
	}
	task_unlock(t);
}
#endif
'''
    s = s + fn
    open(p, 'w').write(s)
PY
grep -c 'j2-threaddump' bsd/kern/bsd_init.c osfmk/kern/exception.c
