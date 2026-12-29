#!/bin/bash
# Dijalankan dalam xnu/. SMP MT6737T: iokit/Kernel/J2CPU.cpp, pintu masuk inti sekunder (start.s), SGI GICv2, max cpus dari topologi.
# Aktif hanya dgn boot-arg cpus=2..4; cpus=1 = perilaku lama.
set -euo pipefail
FILES="$(cd "$(dirname "$0")/../files" && pwd)"
{ echo '#pragma clang diagnostic ignored "-Weverything"'; cat "$FILES/J2CPU.cpp"; } > iokit/Kernel/J2CPU.cpp
grep -q J2CPU.cpp iokit/conf/files || printf '\n# SMP J2 (ios-j2prime patch 5000)\niokit/Kernel/J2CPU.cpp\t\toptional iokitcpp\n' >> iokit/conf/files
python3 - <<'PY'
def sub(p, pairs):
    s = open(p, encoding='latin-1').read()
    for a, b in pairs:
        assert s.count(a) == 1, (p, s.count(a), a[:70])
        s = s.replace(a, b)
    open(p, 'w', encoding='latin-1').write(s)

p = 'iokit/KernelConfigTables.cpp'
s = open(p).read()
anchor = '    "   {"\n    "     \'IOClass\'         = IOPanicPlatform;"'
if 'J2CPUManager' not in s:
    assert s.count(anchor) == 1
    new = ('    "   {"\n    "     \'IOClass\'         = J2CPUManager;"\n    "     \'IOProviderClass\' = IOResources;"\n'
           '    "     \'IOResourceMatch\' = IOKit;"\n    "     \'IOMatchCategory\' = J2CPUManager;"\n    "   },"\n')
    open(p, 'w').write(s.replace(anchor, new + anchor, 1))

sub('iokit/Kernel/IOPlatformExpert.cpp', [('	ml_init_max_cpus(1);\n', '	ml_init_max_cpus((unsigned int)ml_get_cpu_count());   /* patch 5000: = boot-arg cpus */\n')])

sub('pexpert/arm/pe_identify_machine.c', [
('uint32_t mt6737t_gic_ack(void) {', '''/* patch 5000: SGI 1 (non-secure) ke satu inti; GICD_SGIR = daftar target << 16 | id */
void mt6737t_gic_sgi(unsigned int target);
void
mt6737t_gic_sgi(unsigned int target)
{
	__asm__ volatile ("dsb sy");
	MT6737T_GICD32(0xf00) = (1u << (16 + target)) | 1u;
}
uint32_t mt6737t_gic_ack(void) {'''),
('	MT6737T_GICC32(0x004) = 0xf0; ', '''	MT6737T_GICD8(0x400 + 1) = 0xa0;                      /* patch 5000: SGI 1 (register per-inti) */
	MT6737T_GICD32(0x100) = 1u << 1;
	MT6737T_GICC32(0x004) = 0xf0; '''),
])

sub('osfmk/arm64/sleh.c', [('extern uint32_t mt6737t_gic_ack(void);\n', 'extern uint32_t mt6737t_gic_ack(void);\nextern void cpu_signal_handler(void);\n'),
('''		rtclock_intr(TRUE);
	} else if (id < 1020) {
		mt6737t_gic_mask(id); ''', '''		rtclock_intr(TRUE);
	} else if (id == 1) {
		cpu_signal_handler();   /* patch 5000: IPI antar-inti */
	} else if (id < 1020) {
		mt6737t_gic_mask(id); ''')])

s = open('osfmk/arm64/cpu.c', encoding='latin-1').read()
a = '		(void) PE_cpu_start(cpu_data_ptr->cpu_id, (vm_offset_t)NULL, (vm_offset_t)NULL);\n'
assert s.count(a) == 1
s = s.replace(a, '''#if defined(MT6737T)
		{
			/* patch 5000: inti baru membaca semua ini dgn cache mati (alamat fisik) */
			extern boot_args const_boot_args;
			CleanPoC_DcacheRegion_Force((vm_offset_t)CpuDataEntries, MAX_CPUS * sizeof(cpu_data_entry_t));
			CleanPoC_DcacheRegion_Force((vm_offset_t)cpu_data_ptr, sizeof(cpu_data_t));
			CleanPoC_DcacheRegion_Force((vm_offset_t)&ResetHandlerData, sizeof(ResetHandlerData));
			CleanPoC_DcacheRegion_Force((vm_offset_t)&const_boot_args, sizeof(boot_args));
			CleanPoC_DcacheRegion_Force((vm_offset_t)&sysreg_restore, sizeof(sysreg_restore));
			CleanPoC_DcacheRegion_Force((vm_offset_t)&cpu_ttep, sizeof(cpu_ttep));
			CleanPoC_DcacheRegion_Force(phystokv(BootArgs->topOfKernelData), BOOTSTRAP_TABLE_SIZE);
			__builtin_arm_dsb(DSB_SY);
		}
#endif
''' + a)
s += '''
#if defined(MT6737T)
/* patch 5000: SGI pertama yang ditangani menghapus SIGPdisabled */
boolean_t j2_cpu_signal_is_enabled(int cpu);
boolean_t
j2_cpu_signal_is_enabled(int cpu)
{
	cpu_data_t *cdp = CpuDataEntries[cpu].cpu_data_vaddr;
	return cdp != NULL && !(*(volatile unsigned int *)&cdp->cpu_signal & SIGPdisabled);
}
#endif
'''
open('osfmk/arm64/cpu.c', 'w', encoding='latin-1').write(s)

sub('osfmk/arm64/start.s', [
('''	.align 2
	.globl EXT(resume_idle_cpu)
''', '''#if defined(MT6737T)
/*
 * patch 5000: pintu masuk PSCI CPU_ON (alamat fisik, MMU/cache mati). ATF masuk di EL2 (atau EL1).
 * Keadaan EL2 disamakan dgn drop_to_el1 di loader (phase4/m3), termasuk VMPIDR per inti.
 */
	.align 2
	.globl EXT(j2_secondary_entry)
LEXT(j2_secondary_entry)
	msr		DAIFSet, #0xf
	mrs		x1, CurrentEL
	cmp		x1, #0x8
	b.ne	Lj2_secondary_el1
	mov		x1, #0x80000000
	msr		HCR_EL2, x1
	mov		x1, #0x33ff
	msr		CPTR_EL2, x1
	msr		MDCR_EL2, xzr
	mov		x1, #3
	msr		CNTHCTL_EL2, x1
	msr		CNTVOFF_EL2, xzr
	mrs		x1, MIDR_EL1
	msr		VPIDR_EL2, x1
	mrs		x1, MPIDR_EL1
	msr		VMPIDR_EL2, x1
	msr		VTTBR_EL2, xzr
	mov		x1, #0x0800
	movk	x1, #0x30d0, lsl #16
	msr		SCTLR_EL1, x1
	mov		x1, #0x3c5
	msr		SPSR_EL2, x1
	adrp	x1, Lj2_secondary_el1@page
	add		x1, x1, Lj2_secondary_el1@pageoff
	msr		ELR_EL2, x1
	ic		iallu
	dsb		nsh
	isb		sy
	eret
Lj2_secondary_el1:
	mov		x1, #0x300000
	msr		CPACR_EL1, x1
	msr		SPSel, #1
	isb		sy
	b		EXT(LowResetVectorBase)
#endif /* MT6737T */

	.align 2
	.globl EXT(resume_idle_cpu)
'''),
('''	tlbi	vmalle1
	ic		iallu
#endif
''', '''	tlbi	vmalle1
	ic		iallu
#if defined(MT6737T)
	dsb		sy
	isb		sy
#endif
#endif
'''),
])
PY
grep -c J2CPUManager iokit/KernelConfigTables.cpp
