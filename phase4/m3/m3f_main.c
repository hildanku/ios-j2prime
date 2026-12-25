// M3 langkah 5: loader tahap-2 lengkap (uji): baca pack J2PK dari cache (p27), muat entri "kern" dan "adt"
// ke RAM, verifikasi FNV, isi boot_args (xnu-4903 rev 2), turun EL2->EL1, lompat ke kern dengan x0 = PA boot_args.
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
static int load_entry(const u32 *tab, u32 n, u32 want, u64 *out_load, u32 *out_size, u32 *out_ent)
{
	for (u32 i = 0; i < n; i++) {
		const u32 *en = &tab[i * 8];
		if (en[0] != want || en[1] != 0) continue;
		u32 off = en[2], nsec = en[3], size = en[4], load = en[5], hwant = en[6], ent = en[7];
		log_s("ENTRY "); log_x(want); log_s(" load="); log_x(load); log_s(" size="); log_x(size); log_c('\n');
		for (u32 s = 0; s < nsec; s++) {
			int e = emmc_read1(PACK_LBA + off + s, (u32 *)(unsigned long)(load + s * 512));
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
void hello_main(void)
{
	log_s("M3f loader\n");
	rect(0, 0, W, H, BLACK);
	str(8, 4, "J2 PRIME M3F LOADER", WHITE, 1);
	if ((RD("CurrentEL") >> 2) != 2) { log_s("bukan EL2\n"); goto done; }
	int e = emmc_read1(PACK_LBA, sec);
	if (e || sec[0] != 0x4b50324au || sec[1] != 1 || sec[2] == 0 || sec[2] > 14) { log_kv("header tidak valid err=", (u32)e); scr("BADHDR", sec[0]); goto done; }
	u32 n = sec[2], tab[120]; for (u32 i = 0; i < 120; i++) tab[i] = sec[4 + i];
	u32 th = FNV_INIT; for (u32 i = 0; i < n * 8; i++) { th ^= tab[i]; th *= 16777619u; }
	if (th != sec[3]) { log_s("fnv tabel salah\n"); scr("BADTAB", th); goto done; }
	u64 kl = 0, al = 0; u32 ks = 0, as = 0, kent = 0, dummy = 0;
	if ((e = load_entry(tab, n, 0x6e72656bu /* kern */, &kl, &ks, &kent))) { scr("KERN  ", (u32)e); goto done; }
	if ((e = load_entry(tab, n, 0x00746461u /* adt */, &al, &as, &dummy))) { scr("ADT   ", (u32)e); goto done; }
	if (kl != KERN_LOAD || al != ADT_LOAD || as > 0x100000) { log_s("alamat muat/ukuran ADT di luar tata letak\n"); scr("LAYOUT", (u32)al); goto done; }
	// boot_args di BOOTARGS_PA: nol dulu, lalu isi
	volatile u32 *z = (volatile u32 *)(unsigned long)BOOTARGS_PA; for (u32 i = 0; i < sizeof(boot_args) / 4; i++) z[i] = 0;
	boot_args *ba = (boot_args *)(unsigned long)BOOTARGS_PA;
	ba->Revision = 2; ba->Version = 2;
	ba->virtBase = VIRT_BASE; ba->physBase = PHYS_BASE; ba->memSize = MEM_SIZE; ba->topOfKernelData = TOP_KDATA;
	ba->Video.v_baseAddr = FB0; ba->Video.v_display = 0; ba->Video.v_rowBytes = W * 4; ba->Video.v_width = W; ba->Video.v_height = H;
	ba->Video.v_depth = 32 | (1u << 16);	/* depth 32 bpp, scale field 1 => v_scale 2 (iPhone 5s) */
	ba->machineType = 0;
	ba->deviceTreeP = VIRT_BASE + (ADT_LOAD - PHYS_BASE);
	ba->deviceTreeLength = as;
	const char *cl = CMDLINE; for (u32 i = 0; cl[i] && i < 255; i++) ba->CommandLine[i] = cl[i];
	ba->bootFlags = 0; ba->memSizeActual = MEM_SIZE;
	__asm__ volatile("dsb sy");
	log_kv("boot_args PA=", (u32)BOOTARGS_PA); log_kv("deviceTreeP lo=", (u32)ba->deviceTreeP); log_kv("deviceTreeLength=", as);
	scr("LOADED", ks); scr("BOOTARG", (u32)BOOTARGS_PA); scr("JUMP  ", (u32)(kl + kent));
	log_s("turun ke EL1, lompat ke kern dengan x0=boot_args\n");
	wdt_kick();
	drop_to_el1(kl + kent, BOOTARGS_PA, PHYS_BASE + 0x1000000ull);	/* SP_EL1 sementara: 16 MiB di atas physBase */
done:
	__asm__ volatile("dsb sy");
	log_s("M3f loader berhenti (WDT akan mereset)\n");
	for (;;) __asm__ volatile("wfi");
}
