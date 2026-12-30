#!/bin/bash
# Dijalankan dalam xnu/ SETELAH 5300. Istirahat CPU lewat WFE (boot-arg wfi=3).
#  - wfi=1 (bawaan Apple): platform_cache_idle_enter() mengosongkan L1 per set/way lalu WFI; pada 4 inti (#30-#32) tiga inti berhenti melayani interupsi.
#  - wfi=0: tak pernah istirahat; 4 inti berputar terus, 75 C dalam 9,5 menit (#38).
#  - wfi=3: cache tetap koheren, inti tidur dgn WFE dan dibangunkan event stream timer tiap ±79 us untuk membaca ISR_EL1 (interupsi tertunda terbaca
#    walau DAIF tertutup). Tak bergantung pada pembangunan oleh GIC, jadi tak bisa tidur selamanya.
# j2_idle_abs[] = lama istirahat per inti (dicetak J2Sensors.cpp).
set -euo pipefail
python3 - <<'PY'
p = 'osfmk/arm64/cpu.c'
s = open(p).read()
def sub(a, b):
    global s
    assert s.count(a) == 1, 'jangkar tidak unik/ada: ' + a[:60]
    s = s.replace(a, b, 1)
sub('static int wfi = 1;\n', '''static int wfi = 1;
volatile uint64_t j2_idle_abs[8];

/* patch 5500; interupsi tertutup saat masuk dan keluar */
static void
j2_idle_wfe(unsigned int cpu)
{
	uint64_t old, isr, t0 = mach_absolute_time();
	__asm__ volatile ("mrs %0, CNTKCTL_EL1" : "=r"(old));
	/* bit 9 dari 13 MHz: jatuh tiap 1024 detak = 78,8 us */
	uint64_t cur = (old & ~(uint64_t)CNTKCTL_EL1_EVENTI_MASK) | (9ULL << CNTKCTL_EL1_EVENTI_SHIFT) | CNTKCTL_EL1_EVNTEN | CNTKCTL_EL1_EVENTDIR;
	__asm__ volatile ("msr CNTKCTL_EL1, %0\\n\\tisb\\n\\tdsb sy" : : "r"(cur));
	for (;;) {
		__asm__ volatile ("isb\\n\\tmrs %0, ISR_EL1" : "=r"(isr));
		if (isr & 0x1c0) {                      /* A, I, F */
			break;
		}
		__asm__ volatile ("wfe" : : : "memory");
	}
	__asm__ volatile ("msr CNTKCTL_EL1, %0\\n\\tisb" : : "r"(old));
	j2_idle_abs[cpu & 7] += mach_absolute_time() - t0;
}
''')
sub('	if (wfi) {\n		platform_cache_idle_enter();\n', '''	if (wfi == 3) {
		j2_idle_wfe(cpu_data_ptr->cpu_number);
	} else if (wfi) {
		platform_cache_idle_enter();
''')
sub('			wfi = 0;\n			break;\n', '			wfi = 0;\n			break;\n\n		case 3:\n			wfi = 3;\n			break;\n')
open(p, 'w').write(s)
PY
grep -c j2_idle osfmk/arm64/cpu.c
