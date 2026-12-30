#!/bin/bash
# Dijalankan dalam xnu/ SETELAH 5000. Pemantau inti: uji HP #30-#32 (cpus=4), tiga dari empat inti berhenti menjawab IPI dan timer kernel mati.
# Tiap IRQ mencatat hidupnya inti itu; tiap 10 dtk inti mana pun yang masih menerima IRQ mencetak keadaan SEMUA inti (tak bergantung thread/timer_call):
#   j2mon t=<dtk> c<inti> n=<jumlah IRQ> diam=<ms sejak IRQ terakhir> id=<IRQ terakhir> pc=<pc terpotong> tidur=<0/1/2> sig=<cpu_signal>
# tidur: 1 = masuk WFI dan belum keluar, 2 = sudah keluar WFI, 0 = belum pernah idle. diam besar + tidur 1 = WFI tak terbangun; + tidur 2 = tersangkut di kode.
set -euo pipefail
python3 - <<'PY'
def sub(p, pairs):
    s = open(p, encoding='latin-1').read()
    for a, b in pairs:
        assert s.count(a) == 1, (p, s.count(a), a[:70])
        s = s.replace(a, b)
    open(p, 'w', encoding='latin-1').write(s)

sub('osfmk/arm64/sleh.c', [
('extern void mt6737t_gic_mask(uint32_t);\n', '''extern void mt6737t_gic_mask(uint32_t);
/* patch 5300: pemantau inti */
#include <kern/clock.h>
struct j2_mon {
	volatile uint64_t n, t, pc;
	volatile uint32_t id, idle;
} __attribute__((aligned(64)));
extern struct j2_mon j2_mon[4];
struct j2_mon j2_mon[4];
static volatile uint32_t j2_mon_slot;
static void
j2_mon_irq(cpu_data_t *cdp, uint32_t id)
{
	struct j2_mon *m = &j2_mon[cdp->cpu_number & 3];
	uint64_t now = mach_absolute_time(), ns;
	uint32_t slot, old = j2_mon_slot;
	int i;

	m->n++;
	m->t = now;
	m->id = id;
	m->pc = cdp->cpu_int_state ? get_saved_state_pc(cdp->cpu_int_state) : 0;
	absolutetime_to_nanoseconds(now, &ns);
	slot = (uint32_t)(ns / 10000000000ULL);
	if (slot == old || (slot > 60 && slot % 6) || !__sync_bool_compare_and_swap(&j2_mon_slot, old, slot)) {
		return;
	}
	for (i = 0; i < 4; i++) {
		cpu_data_t *c = (cpu_data_t *)CpuDataEntries[i].cpu_data_vaddr;
		uint64_t t = j2_mon[i].t, ago = 0;
		if (c == NULL || t == 0) {
			continue;
		}
		if (now > t) {
			absolutetime_to_nanoseconds(now - t, &ago);
		}
		kprintf("j2mon t=%u c%d n=%llu diam=%llu id=%u pc=0x%llx tidur=%u sig=0x%x\\n", (uint32_t)(ns / 1000000000ULL), i,
		    j2_mon[i].n, ago / 1000000ULL, j2_mon[i].id, j2_mon[i].pc, j2_mon[i].idle, *(volatile unsigned int *)&c->cpu_signal);
	}
}
'''),
('	uint32_t id = iar & 0x3ff;\n', '	uint32_t id = iar & 0x3ff;\n\n	j2_mon_irq(cdp, id);\n'),
])
sub('osfmk/arm64/cpu.c', [
('		__builtin_arm_dsb(DSB_SY);\n		__builtin_arm_wfi();\n', '''#if defined(MT6737T)
		/* patch 5300 */
		extern struct { volatile uint64_t n, t, pc; volatile uint32_t id, idle; } __attribute__((aligned(64))) j2_mon[4];
		j2_mon[cpu_data_ptr->cpu_number & 3].idle = 1;
#endif
		__builtin_arm_dsb(DSB_SY);
		__builtin_arm_wfi();
#if defined(MT6737T)
		j2_mon[cpu_data_ptr->cpu_number & 3].idle = 2;
#endif
'''),
])
PY
grep -c j2_mon osfmk/arm64/sleh.c osfmk/arm64/cpu.c
