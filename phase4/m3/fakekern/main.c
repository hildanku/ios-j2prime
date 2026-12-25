// "Kernel" palsu: memeriksa kontrak boot loader (boot_args xnu-4903 + ADT) seperti yang akan dilakukan XNU.
#include "common.h"
#include "console.h"
#include "bootargs.h"
#define RD(reg) ({ unsigned long _v; __asm__ volatile("mrs %0, " reg : "=r"(_v)); _v; })
static int row = 2, bad = 0;
// MMU mati = memori device: akses u64 harus rata 8, nilai ADT hanya rata 4 -> baca dua u32.
static u64 rd64(const u8 *p) { return (u64)*(const u32 *)p | ((u64)*(const u32 *)(p + 4) << 32); }
void exc_c(unsigned long idx) {
	unsigned long esr = RD("esr_el1"), elr = RD("elr_el1"), far = RD("far_el1");
	log_s("EXC idx="); log_x((u32)idx); log_s(" esr="); log_x((u32)esr); log_s(" elr="); log_x((u32)elr); log_s(" far="); log_x((u32)far); log_c('\n');
	for (;;) __asm__ volatile("wfi");
}
static void scr(const char *k, u32 v) { char b[9]; hex8(b, v); int x = str(8, 8 + row * 20, k, YEL, 1); str(x + 8, 8 + row * 20, b, WHITE, 1); row++; }
static void chk(int ok, const char *m) { log_s(ok ? "OK    " : "GAGAL "); log_s(m); log_c('\n'); bad += !ok; }
// ADT: node = {u32 nprops, u32 nchildren}; prop = {char name[32], u32 len(bit31 flag), value dipad 4}
static int streq(const u8 *a, const char *b) { while (*b) if (*a++ != (u8)*b++) return 0; return *a == 0; }
static const u8 *skip_node(const u8 *p) {
	u32 np = *(const u32 *)p, nc = *(const u32 *)(p + 4); p += 8;
	for (u32 i = 0; i < np; i++) p += 36 + ((*(const u32 *)(p + 32) & 0x7fffffff) + 3 & ~3u);
	for (u32 i = 0; i < nc; i++) p = skip_node(p);
	return p;
}
static const u8 *prop(const u8 *node, const char *key, u32 *len) {
	u32 np = *(const u32 *)node; const u8 *p = node + 8;
	for (u32 i = 0; i < np; i++) { u32 l = *(const u32 *)(p + 32) & 0x7fffffff; if (streq(p, key)) { *len = l; return p + 36; } p += 36 + ((l + 3) & ~3u); }
	return 0;
}
static const u8 *child(const u8 *node, const char *name) {	// anak langsung dengan property name == name
	u32 np = *(const u32 *)node, nc = *(const u32 *)(node + 4); const u8 *p = node + 8;
	for (u32 i = 0; i < np; i++) p += 36 + ((*(const u32 *)(p + 32) & 0x7fffffff) + 3 & ~3u);
	for (u32 i = 0; i < nc; i++) { u32 l; const u8 *nm = prop(p, "name", &l); if (nm && streq(nm, name)) return p; p = skip_node(p); }
	return 0;
}
// --- Percobaan CPUXGPT: nyalakan counter arch timer lewat SMC ATF (MTK_SIP_KERNEL_MCUSYS_WRITE), seperti mt_cpuxgpt.c Linux ---
static unsigned long smc(unsigned long fn, unsigned long a, unsigned long b, unsigned long c) {
	register unsigned long x0 __asm__("x0") = fn, x1 __asm__("x1") = a, x2 __asm__("x2") = b, x3 __asm__("x3") = c;
	__asm__ volatile("smc #0" : "+r"(x0) : "r"(x1), "r"(x2), "r"(x3) : "x4", "x5", "x6", "x7", "x8", "x9", "x10", "x11", "x12", "x13", "x14", "x15", "x16", "x17", "memory");
	return x0;
}
#define XGPT_BASE 0x10200000ul
static u32 xgpt_read(u32 idx) { smc(0x82000201, XGPT_BASE + 0x674, idx, 0); return *(volatile u32 *)(XGPT_BASE + 0x670); }
static void xgpt_write(u32 idx, u32 v) { smc(0x82000201, XGPT_BASE + 0x674, idx, 0); smc(0x82000201, XGPT_BASE + 0x670, v, 0); }
static unsigned long cnt_probe(const char *tag) {
	unsigned long a = RD("cntpct_el0"); for (volatile u32 i = 0; i < 300000; i++) {} unsigned long b = RD("cntpct_el0");
	log_s(tag); log_s(" CNTPCT a="); log_x((u32)a); log_s(" b="); log_x((u32)b); log_s(b != a ? " BERJALAN\n" : " BEKU\n");
	return b != a;
}
static void xgpt_experiment(void)
{
	log_s("== CPUXGPT percobaan\n");
	log_kv("CNTFRQ=", (u32)RD("cntfrq_el0")); log_kv("GPT4(ref)=", *(volatile u32 *)0x10004048);
	cnt_probe("sebelum");
	u32 ctl = xgpt_read(0), sta = xgpt_read(1);
	log_kv("XGPT CTL awal=", ctl); log_kv("XGPT STA awal=", sta);
	xgpt_write(0, (ctl & ~0x700u) | 0x100u | 0x1u);	/* CLK_DIV1 | EN_CPUXGPT */
	log_kv("XGPT CTL sesudah=", xgpt_read(0));
	cnt_probe("sesudah_enable");
	unsigned long v = RD("cntvct_el0"); log_kv("CNTVCT=", (u32)v);
}
void fk_main(const boot_args *ba)
{
	u32 l;
	xgpt_experiment();
	log_s("FAKEKERN ran\n"); log_kv("CurrentEL=EL", (u32)(RD("CurrentEL") >> 2)); log_kv("x0 boot_args=", (u32)(unsigned long)ba);
	chk((unsigned long)ba == BOOTARGS_PA, "x0 = PA boot_args yang diharapkan");
	chk(ba->Revision == 2 && ba->Version == 2, "Revision/Version = 2");
	chk(ba->physBase == PHYS_BASE && ba->memSize == MEM_SIZE && ba->virtBase == VIRT_BASE, "virtBase/physBase/memSize");
	chk(ba->topOfKernelData >= BOOTARGS_PA + sizeof(boot_args), "topOfKernelData di atas boot_args");
	chk(ba->Video.v_baseAddr == FB0 && ba->Video.v_width == W && ba->Video.v_height == H && ba->Video.v_rowBytes == W * 4, "Video");
	chk((ba->Video.v_depth & 0xff) == 32 && ((ba->Video.v_depth >> 16) & 0xff) + 1 == 2, "Video depth 32 bpp, scale 2");
	log_s("CommandLine="); log_s(ba->CommandLine); log_c('\n');
	chk(ba->CommandLine[0] == '-' && ba->CommandLine[1] == 'v', "CommandLine mulai '-v'");
	// deviceTreeP = VA kernel; ubah ke PA seperti arm_vm_init: pa = va - virtBase + physBase
	u64 adt_pa = ba->deviceTreeP - ba->virtBase + ba->physBase;
	log_kv("ADT PA=", (u32)adt_pa); log_kv("ADT len=", ba->deviceTreeLength);
	chk(adt_pa == ADT_LOAD, "deviceTreeP -> PA ADT");
	const u8 *root = (const u8 *)adt_pa;
	chk(skip_node(root) == root + ba->deviceTreeLength, "ADT: skip_node(root) habis tepat di deviceTreeLength");
	const u8 *ch = child(root, "chosen"); chk(ch != 0, "ADT /chosen");
	const u8 *db = ch ? prop(ch, "dram-base", &l) : 0; chk(db && l == 8 && rd64(db) == ba->physBase, "ADT dram-base == physBase");
	const u8 *ds = ch ? prop(ch, "dram-size", &l) : 0; chk(ds && l == 8 && rd64(ds) == ba->memSize, "ADT dram-size == memSize");
	const u8 *cpus = child(root, "cpus"), *c0 = cpus ? child(cpus, "cpu0") : 0;
	const u8 *st = c0 ? prop(c0, "state", &l) : 0; chk(st && streq(st, "running"), "ADT /cpus/cpu0 state=running");
	const u8 *io = child(root, "arm-io"); const u8 *rg = io ? prop(io, "ranges", &l) : 0;
	chk(rg && l >= 16 && rd64(rg + 8) == 0x10000000ull, "ADT arm-io ranges[1] = 0x10000000");
	const u8 *tt = prop(root, "target-type", &l); chk(tt && streq(tt, "N51"), "ADT target-type = N51");
	rect(0, 0, W, H, BLACK); str(8, 4, "J2 PRIME FAKEKERN", WHITE, 1);
	scr("EL    ", (u32)(RD("CurrentEL") >> 2)); scr("BOOTAR", (u32)(unsigned long)ba); scr("ADTPA ", (u32)adt_pa); scr("BAD   ", (u32)bad);
	log_s(bad ? "FAKEKERN GAGAL\n" : "FAKEKERN OK\n");
	__asm__ volatile("dsb sy");
	log_s("fakekern done (WDT akan mereset)\n");
	for (;;) __asm__ volatile("wfi");
}
