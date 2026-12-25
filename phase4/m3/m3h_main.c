// M3 langkah 6 (M3h): loader Mach-O. Pack (scripts/mkkernpack.py): entri k0..kN = segmen kernel (alamat muat = PA),
// kmeta = {vm teks, entry VA, extent}, adt. Loader: nol-kan extent kernel, muat segmen, taruh ADT dan boot_args tepat di
// atas kernel (alamat dihitung), isi boot_args (xnu-4903 rev 2), turun EL2->EL1, lompat ke entry LC_UNIXTHREAD
// (PA = KERN_LOAD + entryVA - vm teks) dengan x0 = PA boot_args.
#include "emmc.h"
#include "console.h"
#include "bootargs.h"
#define PACK_LBA 6701056u
static int row = 2;
static void scr(const char *k, u32 v) {
	char b[9]; hex8(b, v);
	int x = str(8, 8 + row * 20, k, YEL, 1); str(x + 8, 8 + row * 20, b, WHITE, 1); row++;
}
static u32 sec[128];
#define RD(reg) ({ unsigned long _v; __asm__ volatile("mrs %0, " reg : "=r"(_v)); _v; })
static u32 fnv_mem(const volatile u32 *p, u32 n) { u32 h = FNV_INIT; for (u32 i = 0; i < n; i++) { h ^= p[i]; h *= 16777619u; } return h; }
static void __attribute__((noreturn)) drop_to_el1(unsigned long entry, unsigned long arg, unsigned long sp1)
{
	__asm__ volatile(
		"mov	x19, %0\n mov	x20, %1\n mov	x21, %2\n"
		"mov	x1, #0x80000000\n msr	hcr_el2, x1\n"
		"mov	x1, #0x33ff\n msr	cptr_el2, x1\n msr	mdcr_el2, xzr\n"
		"mov	x1, #3\n msr	cnthctl_el2, x1\n msr	cntvoff_el2, xzr\n"
		"mrs	x1, midr_el1\n msr	vpidr_el2, x1\n mrs	x1, mpidr_el1\n msr	vmpidr_el2, x1\n"
		"ldr	x1, =0x30d00800\n msr	sctlr_el1, x1\n"
		"mov	x1, #0x300000\n msr	cpacr_el1, x1\n"
		"msr	sp_el1, x21\n"
		"mov	x1, #0x3c5\n msr	spsr_el2, x1\n msr	elr_el2, x19\n"
		"ic	iallu\n dsb	nsh\n isb\n"
		"mov	x0, x20\n eret\n"
		:: "r"(entry), "r"(arg), "r"(sp1) : "x0", "x1", "x19", "x20", "x21", "memory");
	__builtin_unreachable();
}
// Muat entri bernama want (4 huruf, LE) dari tabel; kembalikan 0 = ok, mengisi *out_load, *out_size, *out_ent.
static int load_entry(const u32 *tab, u32 n, u32 want, u32 want1, u64 override, u64 *out_load, u32 *out_size, u32 *out_ent)
{
	for (u32 i = 0; i < n; i++) {
		const u32 *en = &tab[i * 8];
		if (en[0] != want || en[1] != want1) continue;
		u32 off = en[2], nsec = en[3], size = en[4], hwant = en[6], ent = en[7];
		u64 load = override ? override : en[5];
		log_s("ENTRY "); log_x(want); log_s(" load="); log_x((u32)load); log_s(" size="); log_x(size); log_c('\n');
		for (u32 s = 0; s < nsec; s++) {
			int e = emmc_read1(PACK_LBA + off + s, (u32 *)(unsigned long)(load + (u64)s * 512));
			if (e) { log_s("ERR sektor "); log_x(s); log_s(" code="); log_x((u32)e); log_c('\n'); return 2; }
			if (!((s + 1) & 63)) wdt_kick();
		}
		__asm__ volatile("dsb sy");
		u32 got = fnv_mem((const volatile u32 *)(unsigned long)load, (size + 3) / 4);
		log_kv("fnv hit=", got); log_kv("fnv hdr=", hwant);
		if (got != hwant) return 3;
		*out_load = load; *out_size = size; *out_ent = ent; return 0;
	}
	return 1;
}
// --- Nyalakan counter arch timer (CPUXGPT) lewat SMC ATF, seperti mt_cpuxgpt.c Linux; kernel butuh CNTPCT/CNTVCT berjalan ---
static unsigned long smc(unsigned long fn, unsigned long a, unsigned long b, unsigned long c) {
	register unsigned long x0 __asm__("x0") = fn, x1 __asm__("x1") = a, x2 __asm__("x2") = b, x3 __asm__("x3") = c;
	__asm__ volatile("smc #0" : "+r"(x0) : "r"(x1), "r"(x2), "r"(x3) : "x4", "x5", "x6", "x7", "x8", "x9", "x10", "x11", "x12", "x13", "x14", "x15", "x16", "x17", "memory");
	return x0;
}
#define XGPT_BASE 0x10200000ul
static u32 xgpt_read(u32 idx) { smc(0x82000201, XGPT_BASE + 0x674, idx, 0); return *(volatile u32 *)(XGPT_BASE + 0x670); }
static void xgpt_write(u32 idx, u32 v) { smc(0x82000201, XGPT_BASE + 0x674, idx, 0); smc(0x82000201, XGPT_BASE + 0x670, v, 0); }
static int cnt_runs(void) { unsigned long a = RD("cntpct_el0"); for (volatile u32 i = 0; i < 300000; i++) {} return RD("cntpct_el0") != a; }
static void start_counter(void)
{
	log_kv("CNTFRQ=", (u32)RD("cntfrq_el0")); log_s(cnt_runs() ? "CNTPCT sebelum: BERJALAN\n" : "CNTPCT sebelum: BEKU\n");
	u32 ctl = xgpt_read(0); log_kv("XGPT CTL awal=", ctl);
	xgpt_write(0, (ctl & ~0x700u) | 0x100u | 0x1u);		/* CLK_DIV1 | EN_CPUXGPT */
	log_kv("XGPT CTL sesudah=", xgpt_read(0)); log_s(cnt_runs() ? "CNTPCT sesudah: BERJALAN\n" : "CNTPCT sesudah: BEKU\n");
}
#define KMETA_SCRATCH 0x43e00000ull
#define ALIGN_UP(x, a) (((x) + (a) - 1) & ~((u64)(a) - 1))
static void zero_range(u64 pa, u64 len)
{
	volatile u32 *p = (volatile u32 *)(unsigned long)pa;
	for (u64 i = 0; i < len / 4; i++) { p[i] = 0; if (!(i & 0xffff)) wdt_kick(); }
}
void hello_main(void)
{
	log_s("M3h loader (Mach-O)\n");
	rect(0, 0, W, H, BLACK);
	str(8, 4, "J2 PRIME M3H MACH-O LOADER", WHITE, 1);
	if ((RD("CurrentEL") >> 2) != 2) { log_s("bukan EL2\n"); goto done; }
	int e = emmc_read1(PACK_LBA, sec);
	if (e || sec[0] != 0x4b50324au || sec[1] != 1 || sec[2] == 0 || sec[2] > 14) { log_kv("header tidak valid err=", (u32)e); scr("BADHDR", sec[0]); goto done; }
	u32 n = sec[2], tab[120]; for (u32 i = 0; i < 120; i++) tab[i] = sec[4 + i];
	u32 th = FNV_INIT; for (u32 i = 0; i < n * 8; i++) { th ^= tab[i]; th *= 16777619u; }
	if (th != sec[3]) { log_s("fnv tabel salah\n"); scr("BADTAB", th); goto done; }
	// 1) kmeta
	u64 ml = 0; u32 ms = 0, dummy = 0;
	if ((e = load_entry(tab, n, 0x74656d6bu /* "kmet" */, 0x00000061u /* "a" */, KMETA_SCRATCH, &ml, &ms, &dummy))) { scr("KMETA ", (u32)e); goto done; }
	volatile u32 *km = (volatile u32 *)(unsigned long)KMETA_SCRATCH;
	if (km[0] != 0x31544d4bu) { log_kv("kmeta magic salah=", km[0]); scr("KMAGIC", km[0]); goto done; }
	u64 text_va = (u64)km[1] | ((u64)km[2] << 32), entry_va = (u64)km[3] | ((u64)km[4] << 32);
	u32 extent = km[5], nseg = km[6];
	log_kv("text_va lo=", (u32)text_va); log_kv("entry_va lo=", (u32)entry_va); log_kv("extent=", extent); log_kv("nseg=", nseg);
	if (nseg == 0 || nseg > 10 || extent < 0x10000 || extent > 0x2000000 || entry_va < text_va || entry_va - text_va >= extent) { log_s("kmeta tidak masuk akal\n"); scr("KMETA!", extent); goto done; }
	// 2) nol-kan extent kernel (zerofill/bss), lalu muat segmen
	scr("EXTENT", extent);
	zero_range(KERN_LOAD, extent);
	for (u32 i = 0; i < nseg; i++) {
		u64 l = 0; u32 sz = 0, en = 0;
		if ((e = load_entry(tab, n, 0x6bu | (0x30u + i) << 8, 0, 0, &l, &sz, &en))) { log_kv("segmen gagal i=", i); scr("SEGERR", i); goto done; }
		if (l < KERN_LOAD || l + sz > KERN_LOAD + extent) { log_s("segmen di luar extent\n"); scr("SEGOUT", (u32)l); goto done; }
	}
	scr("SEGS  ", nseg);
	// 3) ADT dan boot_args tepat di atas kernel
	u64 adt_pa = ALIGN_UP(KERN_LOAD + extent, 0x4000), al = 0; u32 as = 0;
	if ((e = load_entry(tab, n, 0x00746461u, 0, adt_pa, &al, &as, &dummy))) { scr("ADT   ", (u32)e); goto done; }
	u64 ba_pa = ALIGN_UP(adt_pa + as, 0x4000), top = ba_pa + 0x4000;
	if (top + 0x1000000 > PHYS_BASE + MEM_SIZE) { log_s("RAM tidak cukup\n"); goto done; }
	volatile u32 *z = (volatile u32 *)(unsigned long)ba_pa; for (u32 i = 0; i < sizeof(boot_args) / 4; i++) z[i] = 0;
	boot_args *ba = (boot_args *)(unsigned long)ba_pa;
	ba->Revision = 2; ba->Version = 2;
	ba->virtBase = VIRT_BASE; ba->physBase = PHYS_BASE; ba->memSize = MEM_SIZE; ba->topOfKernelData = top;
	ba->Video.v_baseAddr = FB0; ba->Video.v_display = 0; ba->Video.v_rowBytes = W * 4; ba->Video.v_width = W; ba->Video.v_height = H;
	ba->Video.v_depth = 32 | (1u << 16);
	ba->machineType = 0;
	ba->deviceTreeP = VIRT_BASE + (adt_pa - PHYS_BASE);
	ba->deviceTreeLength = as;
	const char *cl = CMDLINE; for (u32 i = 0; cl[i] && i < 255; i++) ba->CommandLine[i] = cl[i];
	ba->bootFlags = 0; ba->memSizeActual = MEM_SIZE;
	__asm__ volatile("dsb sy");
	u64 entry_pa = KERN_LOAD + (entry_va - text_va);
	log_kv("adt_pa=", (u32)adt_pa); log_kv("boot_args PA=", (u32)ba_pa); log_kv("topOfKernelData=", (u32)top); log_kv("entry PA=", (u32)entry_pa);
	scr("ADTPA ", (u32)adt_pa); scr("BOOTAR", (u32)ba_pa); scr("ENTRY ", (u32)entry_pa);
	log_s("turun ke EL1, lompat ke entry kernel dengan x0=boot_args\n");
	start_counter();
	wdt_kick();
	drop_to_el1(entry_pa, ba_pa, PHYS_BASE + 0x1000000ull);
done:
	__asm__ volatile("dsb sy");
	log_s("M3h loader berhenti (WDT akan mereset)\n");
	for (;;) __asm__ volatile("wfi");
}
