// M3 langkah 4: loader tahap-2 -> muat entri "stub" dari pack (cache p27), verifikasi hash,
// turun EL2 -> EL1, lompat ke stub (phase4/m3/stub). Hanya BACA kartu.
#include "emmc.h"
#include "console.h"
#define PACK_LBA 6701056u
static int row = 2;
static void scr(const char *k, u32 v) {
	char b[9]; hex8(b, v);
	int x = str(8, 8 + row * 20, k, YEL, 1); str(x + 8, 8 + row * 20, b, WHITE, 1); row++;
}
static u32 sec[128];
#define RD(reg) ({ unsigned long _v; __asm__ volatile("mrs %0, " reg : "=r"(_v)); _v; })
static u32 fnv_mem(const volatile u32 *p, u32 n) { u32 h = FNV_INIT; for (u32 i = 0; i < n; i++) { h ^= p[i]; h *= 16777619u; } return h; }

// Turun ke EL1h dan lompat ke entry (x0 = argumen, mis. pointer boot-args). Tidak kembali.
static void __attribute__((noreturn)) drop_to_el1(unsigned long entry, unsigned long arg, unsigned long sp1)
{
	__asm__ volatile(
		"mov	x19, %0\n"
		"mov	x20, %1\n"
		"mov	x21, %2\n"
		"mov	x1, #0x80000000\n"		/* HCR_EL2: RW=1 (EL1 = AArch64), tanpa trap */
		"msr	hcr_el2, x1\n"
		"mov	x1, #0x33ff\n"			/* CPTR_EL2: tanpa trap FP/SIMD */
		"msr	cptr_el2, x1\n"
		"msr	mdcr_el2, xzr\n"
		"mov	x1, #3\n"			/* CNTHCTL_EL2: EL1 boleh akses counter/timer fisik */
		"msr	cnthctl_el2, x1\n"
		"msr	cntvoff_el2, xzr\n"
		"mrs	x1, midr_el1\n"
		"msr	vpidr_el2, x1\n"
		"mrs	x1, mpidr_el1\n"
		"msr	vmpidr_el2, x1\n"
		"ldr	x1, =0x30d00800\n"		/* SCTLR_EL1: hanya bit RES1; MMU/cache mati */
		"msr	sctlr_el1, x1\n"
		"mov	x1, #0x300000\n"		/* CPACR_EL1: FP/SIMD terbuka di EL1 */
		"msr	cpacr_el1, x1\n"
		"msr	sp_el1, x21\n"
		"mov	x1, #0x3c5\n"			/* SPSR_EL2: EL1h, DAIF tertutup */
		"msr	spsr_el2, x1\n"
		"msr	elr_el2, x19\n"
		"ic	iallu\n"
		"dsb	nsh\n"
		"isb\n"
		"mov	x0, x20\n"
		"eret\n"
		:: "r"(entry), "r"(arg), "r"(sp1) : "x0", "x1", "x19", "x20", "x21", "memory");
	__builtin_unreachable();
}

void hello_main(void)
{
	log_s("M3e loader\n");
	rect(0, 0, W, H, BLACK);
	str(8, 4, "J2 PRIME M3E LOADER", WHITE, 1);
	u32 el = (u32)(RD("CurrentEL") >> 2);
	log_kv("loader CurrentEL=EL", el);
	log_kv("HCR_EL2=", (u32)RD("hcr_el2")); log_kv("SCTLR_EL2=", (u32)RD("sctlr_el2"));
	log_kv("CPTR_EL2=", (u32)RD("cptr_el2")); log_kv("CNTHCTL_EL2=", (u32)RD("cnthctl_el2"));
	log_kv("ID_AA64PFR0=", (u32)RD("id_aa64pfr0_el1"));
	if (el != 2) { log_s("bukan EL2, berhenti\n"); scr("EL!=2 ", el); goto done; }
	int e = emmc_read1(PACK_LBA, sec);
	log_kv("hdr read err=", (u32)e);
	if (e || sec[0] != 0x4b50324au || sec[1] != 1 || sec[2] == 0 || sec[2] > 14) { log_s("header tidak valid\n"); scr("BADHDR", sec[0]); goto done; }
	u32 n = sec[2], tab[120]; for (u32 i = 0; i < 120; i++) tab[i] = sec[4 + i];
	u32 th = FNV_INIT; for (u32 i = 0; i < n * 8; i++) { th ^= tab[i]; th *= 16777619u; }
	if (th != sec[3]) { log_s("fnv tabel salah\n"); scr("BADTAB", th); goto done; }
	for (u32 i = 0; i < n; i++) {
		const u32 *en = &tab[i * 8];
		if (en[0] != 0x62757473u /* "stub" LE: s,t,u,b */) continue;
		u32 off = en[2], nsec = en[3], size = en[4], load = en[5], want = en[6];
		log_s("ENTRY stub load="); log_x(load); log_s(" size="); log_x(size); log_c('\n');
		for (u32 s = 0; s < nsec; s++) {
			e = emmc_read1(PACK_LBA + off + s, (u32 *)(unsigned long)(load + s * 512));
			if (e) { log_s("ERR sektor "); log_x(s); log_s(" code="); log_x((u32)e); log_c('\n'); scr("LOADER", (u32)e); goto done; }
		}
		__asm__ volatile("dsb sy");
		u32 got = fnv_mem((const volatile u32 *)(unsigned long)load, (size + 3) / 4);
		log_kv("fnv hit=", got); log_kv("fnv hdr=", want);
		if (got != want) { scr("MISS  ", got); goto done; }
		scr("LOADED", got); scr("JUMP  ", load);
		log_s("turun ke EL1 dan lompat\n");
		wdt_kick();
		drop_to_el1(load, 0, 0x60200000ul);
	}
	log_s("entri stub tidak ada\n"); scr("NOSTUB", 0);
done:
	__asm__ volatile("dsb sy");
	log_s("M3e loader done (WDT akan mereset)\n");
	for (;;) __asm__ volatile("wfi");
}
