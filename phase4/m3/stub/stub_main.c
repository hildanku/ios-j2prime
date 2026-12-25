// Stub uji M3e: berjalan di EL1 setelah loader menurunkan dari EL2. Log ke ramoops + layar.
#include "common.h"
#include "console.h"
static inline u32 gptc(void) { return MMIO32(0x10004000ul + 0x40 + 8); }
#define RD(reg) ({ unsigned long _v; __asm__ volatile("mrs %0, " reg : "=r"(_v)); _v; })
static int row = 2, svc_seen = 0;
static void scr(const char *k, u32 v) {
	char b[9]; hex8(b, v);
	int x = str(8, 8 + row * 20, k, YEL, 1); str(x + 8, 8 + row * 20, b, WHITE, 1); row++;
}
// Dipanggil dari vektor: idx 0..15. SVC (EC 0x15) dari EL1h (idx 4) kembali; lainnya berhenti.
void exc_c(unsigned long idx)
{
	unsigned long esr = RD("esr_el1"), elr = RD("elr_el1"), far = RD("far_el1");
	log_s("EXC idx="); log_x((u32)idx); log_s(" esr="); log_x((u32)esr);
	log_s(" elr="); log_x((u32)elr); log_s(" far="); log_x((u32)far); log_c('\n');
	if ((esr >> 26) == 0x15) { svc_seen++; return; }
	scr("EXC   ", (u32)esr); scr("ELR   ", (u32)elr);
	for (;;) __asm__ volatile("wfi");
}
void stub_main(void)
{
	u32 el = (u32)(RD("CurrentEL") >> 2);
	log_s("STUB ran\n"); log_kv("CurrentEL=EL", el);
	log_kv("SCTLR_EL1=", (u32)RD("sctlr_el1")); log_kv("MIDR=", (u32)RD("midr_el1")); log_kv("MPIDR=", (u32)RD("mpidr_el1"));
	log_kv("ID_AA64PFR0=", (u32)RD("id_aa64pfr0_el1")); log_kv("CNTFRQ=", (u32)RD("cntfrq_el0"));
	unsigned long a = RD("cntpct_el0"); for (volatile u32 i = 0; i < 300000; i++) {} unsigned long b = RD("cntpct_el0");
	log_s(a != b ? "CNTPCT BERJALAN\n" : "CNTPCT BEKU\n");
	log_kv("GPT4=", gptc());
	// SIMD/FP: buka akses di EL1 lalu eksekusi satu instruksi FP
	__asm__ volatile("mrs x0, cpacr_el1\n orr x0, x0, #(3 << 20)\n msr cpacr_el1, x0\n isb" ::: "x0");
	log_kv("CPACR_EL1=", (u32)RD("cpacr_el1"));
	unsigned long fp;
	__asm__ volatile(".arch_extension fp\n mov x1, #0x1234\n fmov d0, x1\n fmov %0, d0" : "=r"(fp) :: "x1", "v0");
	log_kv("FP ok=", (u32)fp);
	__asm__ volatile("svc #0" ::: "memory", "x0");
	log_kv("svc_seen=", (u32)svc_seen);
	rect(0, 0, W, H, BLACK);
	str(8, 4, "J2 PRIME M3E STUB EL1", WHITE, 1);
	scr("EL    ", el); scr("SVC   ", (u32)svc_seen); scr("FP    ", (u32)fp); scr("MIDR  ", (u32)RD("midr_el1"));
	log_s(el == 1 && svc_seen == 1 && fp == 0x1234 ? "M3e STUB OK\n" : "M3e STUB GAGAL\n");
	__asm__ volatile("dsb sy");
	log_s("stub done (WDT akan mereset)\n");
	for (;;) __asm__ volatile("wfi");
}
