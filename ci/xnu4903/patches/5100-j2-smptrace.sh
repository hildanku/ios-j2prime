#!/bin/bash
# Dijalankan dalam xnu/ SETELAH 5000. Penanda tahap (breadcrumb) inti sekunder: uji HP #25, PSCI CPU_ON sukses tetapi inti 1 tak pernah
# mencapai J2CPU::initCPU. j2_smp_mark[cpu] (64 byte per inti): [0] tahap, [1] CurrentEL saat masuk, [2] ESR, [3] ELR, [4] FAR (jebakan vektor awal).
# Tahap: 1 masuk, 2 EL1, 3 data CPU ketemu, 4 sebelum MMU, 5 MMU hidup, 6 trampolin KVA, 7 arm_init_cpu, 8 sesudah cpu_init, 9 menuju slave_main,
#        0xee = exception sebelum vektor kernel, 0xbad = data CPU/penangan reset tak ketemu.
set -euo pipefail
python3 - <<'PY'
def sub(p, pairs):
    s = open(p, encoding='latin-1').read()
    for a, b, n in pairs:
        assert s.count(a) == n, (p, s.count(a), a[:70])
        s = s.replace(a, b)
    open(p, 'w', encoding='latin-1').write(s)

mark = lambda n: '#if defined(MT6737T)\n	J2MARK	%s\n#endif\n' % n
s = open('osfmk/arm64/start.s', encoding='latin-1').read()
def one(a, b):
    global s
    assert s.count(a) == 1, (s.count(a), a[:70])
    s = s.replace(a, b)

# makro + jebakan
one('''/*
 * Checks the reset handler for global and CPU-specific reset-assist functions,
''', '''#if defined(MT6737T)
/* patch 5100: memakai x9-x11 (bebas di seluruh jalur ini); alamat ikut PC (fisik saat MMU mati, KVA sesudah trampolin) */
.macro J2MARK
	adrp	x9, EXT(j2_smp_mark)@page
	add		x9, x9, EXT(j2_smp_mark)@pageoff
	mrs		x10, MPIDR_EL1
	and		x10, x10, #3
	add		x9, x9, x10, lsl #6
	mov		x11, #$0
	str		x11, [x9]
	dsb		sy
.endmacro
#endif

/*
 * Checks the reset handler for global and CPU-specific reset-assist functions,
''')
i = s.index('LEXT(LowExceptionVectorBase)'); j = s.index('.align 12, 0', i)
blk = s[i:j]; assert blk.count('	b		.\n') == 16
s = s[:i] + blk.replace('	b		.\n', '	b		Lj2_low_trap\n') + s[j:]
one('''	.align 2
	.globl EXT(j2_secondary_entry)
''', '''	.align 2
Lj2_low_trap:
	J2MARK	0xee
	mrs		x11, ESR_EL1
	str		x11, [x9, #16]
	mrs		x11, ELR_EL1
	str		x11, [x9, #24]
	mrs		x11, FAR_EL1
	str		x11, [x9, #32]
	dsb		sy
	b		.
	.align 2
	.globl EXT(j2_secondary_entry)
''')
one('''	msr		DAIFSet, #0xf
	mrs		x1, CurrentEL
	cmp		x1, #0x8
''', '''	msr		DAIFSet, #0xf
	J2MARK	1
	mrs		x1, CurrentEL
	str		x1, [x9, #8]
	dsb		sy
	cmp		x1, #0x8
''')
one('Lj2_secondary_el1:\n', 'Lj2_secondary_el1:\n	J2MARK	2\n')
one('Lfound_cpu_data_entry:\n', 'Lfound_cpu_data_entry:\n' + mark('3'))
one('Lskip_cpu_reset_handler:\n', 'Lskip_cpu_reset_handler:\n' + mark('0xbad'))
one('''	// Enable caches and MMU
	mov		x0, #(SCTLR_EL1_DEFAULT & 0xFFFF)
''', mark('4') + '''	// Enable caches and MMU
	mov		x0, #(SCTLR_EL1_DEFAULT & 0xFFFF)
''')
one('''	MSR_SCTLR_EL1_X0
	isb		sy
''', '''	MSR_SCTLR_EL1_X0
	isb		sy
''' + mark('5'))
one('arm_init_tramp:\n', 'arm_init_tramp:\n' + mark('6'))
if '#else\n	b		Lj2_low_trap' in s: raise SystemExit('?')
open('osfmk/arm64/start.s', 'w', encoding='latin-1').write(s)

s = open('osfmk/arm/arm_init.c', encoding='latin-1').read()
i = s.index('\narm_init_cpu(\n'); k = s.rindex('\nvoid', 0, i)
body = s[i:]
def rep(a, b):
    global body
    x = body.index(a); body = body[:x] + b + body[x + len(a):]
M = '#if defined(ARM64_BOARD_CONFIG_MT6737T)\n	j2_smp_mark[cpu_data_ptr->cpu_number & 3][0] = %d;\n#endif\n'
rep('{\n', '{\n' + M % 7)
rep('	cpu_init();\n', '	cpu_init();\n' + M % 8)
rep('	slave_main(NULL);\n', M % 9 + '	slave_main(NULL);\n')
s = s[:k] + '''
#if defined(ARM64_BOARD_CONFIG_MT6737T)
extern volatile uint64_t j2_smp_mark[4][8];
volatile uint64_t j2_smp_mark[4][8] __attribute__((aligned(64))) = { { 0 } };   /* patch 5100 */
#endif
''' + body.join([s[k:i], ''])
open('osfmk/arm/arm_init.c', 'w', encoding='latin-1').write(s)
PY
grep -c 'J2MARK' osfmk/arm64/start.s
grep -c 'j2_smp_mark' osfmk/arm/arm_init.c
