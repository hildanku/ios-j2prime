/*
 * ios-j2prime patch 5000: SMP 4x Cortex-A53 (MT6737T) lewat PSCI (ATF, SMC) + SGI GICv2.
 * Pengganti kext AppleARMCPU: mendaftarkan tiap inti ke Mach (ml_processor_register) lalu menyalakannya satu per satu.
 * Aktif hanya bila boot-arg cpus=N dgn N > 1 (ml_get_cpu_count()). Diadaptasi dari `sweet` (SweetCPU.cpp, patch 0065).
 * Inti yang gagal menyala hanya dicatat (j2cpu:), HP tetap jalan dgn inti lain.
 */
#include <pexpert/arm64/board_config.h>
#if defined(ARM64_BOARD_CONFIG_MT6737T)
#include <IOKit/IOCPU.h>
#include <IOKit/IOLib.h>
#include <IOKit/IOService.h>
#include <kern/processor.h>
#include <kern/thread.h>
#include <pexpert/pexpert.h>

extern "C" {
#include <machine/machine_routines.h>
extern void j2_secondary_entry(void);                   /* osfmk/arm64/start.s */
extern boolean_t j2_cpu_signal_is_enabled(int cpu);     /* osfmk/arm64/cpu.c */
extern void mt6737t_gic_init(boolean_t boot_cpu);       /* pexpert/arm/pe_identify_machine.c */
extern void mt6737t_gic_sgi(unsigned int target);
extern kern_return_t processor_start(processor_t processor);
extern vm_offset_t ml_static_vtop(vm_offset_t);
extern volatile uint64_t j2_smp_mark[4][8];             /* patch 5100: penanda tahap */
extern void FlushPoC_DcacheRegion(vm_offset_t va, unsigned length);
}

#define J2_CPUS 4

static int32_t
j2_psci_cpu_on(uint64_t fn, uint64_t target, uint64_t entry)
{
	register uint64_t x0 __asm__("x0") = fn;
	register uint64_t x1 __asm__("x1") = target;
	register uint64_t x2 __asm__("x2") = entry;
	register uint64_t x3 __asm__("x3") = 0;
	__asm__ volatile ("smc #0" : "+r"(x0), "+r"(x1), "+r"(x2), "+r"(x3) : :
	    "x4", "x5", "x6", "x7", "x8", "x9", "x10", "x11", "x12", "x13", "x14", "x15", "x16", "x17", "cc", "memory");
	return (int32_t)x0;
}

/*
 * Daya inti (MTCMOS) lewat SPM 0x10006000. Uji HP #27: sesudah PSCI CPU_ON, AFFINITY_INFO = 2 (ON_PENDING) dan inti tak menjalankan apa pun;
 * di MT6735/MT6737 kernel yang mengalirkan dayanya. Urutan = spm_mtcmos_ctrl_cpuN(STA_POWER_ON) kernel vendor MT6735.
 * Semua tunggu dibatasi; hasil: 0 = ok, 1 = PWR_STATUS tak naik, 2 = SRAM L1 tak bangun, 3 = pemetaan gagal.
 */
extern "C" vm_offset_t ml_io_map(vm_offset_t phys_addr, vm_size_t size);
#define SPM32(o) (*(volatile uint32_t *)(spm + (o)))
static int
j2_core_power_on(unsigned int cpu, uint32_t *before, uint32_t *after)
{
	static const uint16_t con[4] = { 0x200, 0x218, 0x21c, 0x220 };
	static const uint16_t l1[4] = { 0x25c, 0x264, 0x26c, 0x274 };
	static volatile uint8_t *spm;
	if (spm == NULL) {
		spm = (volatile uint8_t *)ml_io_map(0x10006000UL, 0x1000);
	}
	if (spm == NULL || cpu == 0 || cpu > 3) {
		return 3;
	}
	uint32_t sta = 1u << (13 - cpu);                 /* CPU1 = 12, CPU2 = 11, CPU3 = 10 */
	uint32_t c = con[cpu];
	int err = 0, i;
	SPM32(0x000) = (0xb16u << 16) | 1;               /* buka kunci tulis register daya */
	*before = SPM32(c);
	SPM32(c) |= 1u << 2;                             /* PWR_ON */
	IODelay(1);
	SPM32(c) |= 1u << 3;                             /* PWR_ON_2ND */
	for (i = 0; i < 10000 && !((SPM32(0x60c) & sta) && (SPM32(0x610) & sta)); i++) {
		IODelay(1);
	}
	if (i == 10000) {
		err = 1;
	} else {
		SPM32(c) &= ~(1u << 1);                  /* PWR_ISO */
		SPM32(l1[cpu]) &= ~1u;                   /* L1_PDN */
		for (i = 0; i < 10000 && (SPM32(l1[cpu]) & (1u << 8)); i++) {
			IODelay(1);
		}
		if (i == 10000) {
			err = 2;
		} else {
			IODelay(1);
			SPM32(c) |= 1u << 6;             /* SRAM_ISOINT_B */
			SPM32(c) &= ~(1u << 5);          /* SRAM_CKISO */
			SPM32(c) &= ~(1u << 4);          /* PWR_CLK_DIS */
			SPM32(c) |= 1u << 0;             /* PWR_RST_B: inti lepas dari reset */
		}
	}
	__asm__ volatile ("dsb sy");
	*after = SPM32(c);
	return err;
}

class J2CPU : public IOCPU {
	OSDeclareDefaultStructors(J2CPU);
	const OSSymbol *fName;
	uint32_t fPhys;
public:
	volatile uint32_t fInitialized;
	int32_t fPsci;
	int fPower;
	uint32_t fPwrBefore, fPwrAfter;
	bool startCore(IOService *nub, unsigned int num);
	processor_t processor(void) { return machProcessor; }
	virtual void initCPU(bool boot) override;
	virtual void quiesceCPU(void) override { panic("j2cpu: quiesce tak didukung"); }
	virtual kern_return_t startCPU(vm_offset_t start_paddr, vm_offset_t arg_paddr) override;
	virtual void haltCPU(void) override { panic("j2cpu: halt tak didukung"); }
	virtual void signalCPU(IOCPU *target) override;
	virtual void signalCPUDeferred(IOCPU *target) override { signalCPU(target); }
	virtual void signalCPUCancel(IOCPU *target __unused) override { }
	virtual const OSSymbol *getCPUName(void) override { return fName; }
};
OSDefineMetaClassAndStructors(J2CPU, IOCPU);

bool
J2CPU::startCore(IOService *nub, unsigned int num)
{
	char name[8];
	snprintf(name, sizeof(name), "CPU%u", num);
	fName = OSSymbol::withCString(name);
	fPhys = num;                                     /* MPIDR Aff0 = 0..3 */
	if (fName == NULL || !IOCPU::start(nub)) {
		return false;
	}
	setCPUNumber(num);

	ml_processor_info_t info;
	bzero(&info, sizeof(info));
	info.cpu_id = (cpu_id_t)this;
	info.phys_id = fPhys;
	info.log_id = num;
	info.cluster_type = CLUSTER_TYPE_SMP;
	info.l2_cache_size = 512 * 1024;
	perfmon_interrupt_handler_func pmi = NULL;
	kern_return_t kr = ml_processor_register(&info, &machProcessor, &ipi_handler, &pmi);
	if (kr != KERN_SUCCESS) {
		printf("j2cpu: ml_processor_register(%u) gagal %d\n", num, kr);
		return false;
	}
	return true;
}

/* Berjalan DI inti yang bersangkutan (slave_machine_init/cpu_machine_init), interupsi bisa masih tertutup. */
void
J2CPU::initCPU(bool boot)
{
	if (!boot) {
		panic("j2cpu: resume tak didukung");
	}
	if (getCPUNumber() != 0) {
		mt6737t_gic_init(FALSE);
	}
	setCPUState(kIOCPUStateRunning);
	signalCPU(this);                                 /* SGI ke diri sendiri: penangan menghapus SIGPdisabled */
	__sync_synchronize();
	fInitialized = 1;
}

kern_return_t
J2CPU::startCPU(vm_offset_t start_paddr __unused, vm_offset_t arg_paddr __unused)
{
	uint64_t entry = ml_static_vtop((vm_offset_t)&j2_secondary_entry);
	__asm__ volatile ("dsb sy");
	fPsci = j2_psci_cpu_on(0xC4000003ULL, fPhys, entry);
	if (fPsci == -1) {                               /* NOT_SUPPORTED: ATF lama hanya kenal SMC32 */
		fPsci = j2_psci_cpu_on(0x84000003ULL, fPhys, entry);
	}
	fPower = -1;
	if (fPsci == 0) {
		fPower = j2_core_power_on(fPhys, &fPwrBefore, &fPwrAfter);
	}
	return fPsci == 0 && fPower == 0 ? KERN_SUCCESS : KERN_FAILURE;
}

void
J2CPU::signalCPU(IOCPU *target)
{
	mt6737t_gic_sgi(target->getCPUNumber());
}

class J2CPUManager : public IOService {
	OSDeclareDefaultStructors(J2CPUManager);
public:
	virtual bool start(IOService *provider) override;
};
OSDefineMetaClassAndStructors(J2CPUManager, IOService);

static J2CPU *gJ2CPU[J2_CPUS];
static unsigned int gJ2Count;

static void
j2cpu_thread(void *arg __unused, wait_result_t wr __unused)
{
	unsigned int alive = 0;
	for (unsigned int i = 0; i < gJ2Count; i++) {
		J2CPU *c = gJ2CPU[i];
		if (c == NULL) {
			continue;
		}
		kern_return_t kr = processor_start(c->processor());
		int ms = 0;
		while (ms < 3000 && !(c->fInitialized && j2_cpu_signal_is_enabled((int)i))) {
			IOSleep(5);
			ms += 5;
		}
		bool ok = c->fInitialized && j2_cpu_signal_is_enabled((int)i);
		alive += ok;
		printf("j2cpu: inti %u %s (kr %d psci %d daya %d [0x%x -> 0x%x] init %u, %d ms)\n", i, ok ? "HIDUP" : "TIDAK menyala", kr,
		    c->fPsci, c->fPower, c->fPwrBefore, c->fPwrAfter, c->fInitialized, ms);
		if (!ok) {
			/* baris cache bersih milik kita dibuang dulu: inti sekunder menulis dgn cache mati */
			FlushPoC_DcacheRegion((vm_offset_t)&j2_smp_mark[i][0], 64);
			printf("j2cpu: inti %u tahap 0x%llx EL 0x%llx ESR 0x%llx ELR 0x%llx FAR 0x%llx; AFFINITY_INFO %d / %d; entry 0x%llx\n", i,
			    j2_smp_mark[i][0], j2_smp_mark[i][1], j2_smp_mark[i][2], j2_smp_mark[i][3], j2_smp_mark[i][4],
			    j2_psci_cpu_on(0xC4000004ULL, i, 0), j2_psci_cpu_on(0x84000004ULL, i, 0),
			    (uint64_t)ml_static_vtop((vm_offset_t)&j2_secondary_entry));
			break;                           /* jangan lanjut di atas keadaan yang tak jelas */
		}
	}
	printf("j2cpu: %u dari %u inti jalan\n", alive, gJ2Count);
}

bool
J2CPUManager::start(IOService *provider)
{
	unsigned int n = (unsigned int)ml_get_cpu_count();
	if (n < 2) {
		/* patch 5400: tanpa SGI pertama SIGPdisabled tak pernah hilang, sehingga cpu_idle() tak pernah WFI dan satu inti berputar terus
		 * (j2mon uji #34/#35: tidur=0, sig=0x80000000). `wfi=0` di boot-args mematikan WFI. */
		mt6737t_gic_sgi(0);
		return false;
	}
	if (!IOService::start(provider)) {
		return false;
	}
	gJ2Count = n > J2_CPUS ? J2_CPUS : n;
	for (unsigned int i = 0; i < gJ2Count; i++) {
		char name[8];
		snprintf(name, sizeof(name), "cpu%u", i);
		IOService *nub = new IOService;
		J2CPU *c = new J2CPU;
		if (nub == NULL || c == NULL || !nub->init() || !c->init()) {
			return false;
		}
		nub->setName(name);
		if (!nub->attach(this) || !c->attach(nub) || !c->startCore(nub, i)) {
			printf("j2cpu: inti %u gagal didaftarkan\n", i);
			if (i == 0) {
				return false;
			}
			gJ2Count = i;
			break;
		}
		gJ2CPU[i] = c;
	}
	thread_t thread;
	if (kernel_thread_start(j2cpu_thread, NULL, &thread) != KERN_SUCCESS) {
		return false;
	}
	thread_deallocate(thread);
	return true;
}
#endif /* ARM64_BOARD_CONFIG_MT6737T */
