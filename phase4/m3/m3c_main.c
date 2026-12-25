// M3 langkah 2b: diagnosis CMD18 + verifikasi 8 MiB via CMD17. Hanya BACA dari kartu.
// Tiap varian CMD18 membaca 8 sektor lk (LBA 0x8000); hasil/diagnosis di log ramoops.
#include "emmc.h"
#include "console.h"
#define GPT 0x10004000ul
static u32 gptc(int n) { return MMIO32(GPT + 0x10 * n + 8); }
static int row = 2;
static void scr(const char *k, u32 v) {
	char b[9]; hex8(b, v);
	int x = str(8, 8 + row * 20, k, YEL, 1); str(x + 8, 8 + row * 20, b, WHITE, 1); row++;
}
static void regs(const char *tag) {
	log_s("  "); log_s(tag);
	log_s(" INT="); log_x(mr(MSDC_INT)); log_s(" FIFO="); log_x(mr(MSDC_FIFOCS));
	log_s(" STS="); log_x(mr(SDC_STS)); log_s(" CFG="); log_x(mr(MSDC_CFG));
	log_s(" SDCCFG="); log_x(mr(SDC_CFG)); log_s(" BLK="); log_x(mr(SDC_BLK_NUM)); log_c('\n');
}
#define CMD12_RAW (12u | (7u << 7) | (1u << 14))	/* R1b, stop */
static void recover(void) {
	u32 r = 0; int e = emmc_cmd(CMD12_RAW, 0, &r);
	log_s("  CMD12 err="); log_x((u32)e); log_s(" R1="); log_x(r); log_c('\n');
	mw(MSDC_INT, 0xffffffffu);
	mw(MSDC_FIFOCS, mr(MSDC_FIFOCS) | FIFO_CLR);
	for (volatile u32 i = 0; i < 100000; i++) {}
	e = emmc_cmd(CMD13_RAW, 0x10000u, &r);
	log_s("  CMD13 err="); log_x((u32)e); log_s(" R1="); log_x(r); log_c('\n');
	wdt_kick();
}
// v: 1 = dtyp2 stop=1; 2 = dtyp2 stop=0 (stop manual); 3 = dtyp2 stop=1 tanpa set PIO ulang, n=1
static int variant(int v, u32 n)
{
	log_s("VAR "); log_x((u32)v); log_s(" n="); log_x(n); log_c('\n');
	wdt_kick();
	mw(MSDC_CFG, mr(MSDC_CFG) | (1u << 3));
	mw(MSDC_FIFOCS, mr(MSDC_FIFOCS) | FIFO_CLR);
	u32 g = SPIN_SHORT; while (mr(MSDC_FIFOCS) & FIFO_CLR) if (!--g) break;
	mw(MSDC_INT, 0xffffffffu);
	mw(SDC_BLK_NUM, n);
	u32 raw = v == 2 ? CMD_RAW(18, 1, 2, 0, 512, 0) : CMD18_RAW, resp = 0;
	log_s("  raw="); log_x(raw); log_c('\n');
	int e = emmc_cmd(raw, 0x8000, &resp);
	log_s("  cmd err="); log_x((u32)e); log_s(" R1="); log_x(resp); log_c('\n');
	regs("after cmd");
	if (e) { recover(); return e; }
	u32 total = n * 128, k = 0, h = FNV_INIT; g = SPIN_DATA;
	while (k < total) {
		u32 st = mr(MSDC_INT);
		if (st & (INT_DATCRC | INT_DATTMO)) { log_s("  data err INT="); log_x(st); log_c('\n'); mw(MSDC_INT, st); break; }
		u32 c = mr(MSDC_FIFOCS) & 0xff, got = 0;
		while (c >= 4 && k < total) { u32 w = mr(MSDC_RXDATA); h ^= w; h *= 16777619u; k++; c -= 4; got++; }
		if (got) g = SPIN_DATA; else if (!--g) { log_s("  FIFO timeout\n"); break; }
	}
	log_s("  words="); log_x(k); log_s(" hash="); log_x(h); log_c('\n');
	regs("after data");
	if (v == 2 || k < total) recover();
	else { u32 q = SPIN_SHORT; while (!(mr(MSDC_INT) & INT_XFER)) if (!--q) break; regs("after xfer"); mw(MSDC_INT, 0xffffffffu); }
	return k < total ? -2 : 0;
}
static int stage17(const char *name, u32 lba, u32 nsec, u32 chunk)
{
	log_s("STAGE "); log_s(name); log_s(" GPT4="); log_x(gptc(4)); log_c('\n');
	u32 done = 0, hall = FNV_INIT;
	while (done < nsec) {
		u32 c = nsec - done < chunk ? nsec - done : chunk, h = FNV_INIT;
		int e = emmc_rd(lba + done, c, 0, &h);
		if (e) { log_s("ERR at "); log_x(lba + done); log_s(" code="); log_x((u32)e); log_c('\n'); scr("ERR   ", (u32)e); return -1; }
		log_s("H "); log_x(lba + done); log_c(' '); log_x(h); log_c('\n');
		hall ^= h; hall *= 16777619u; done += c;
	}
	log_s("DONE "); log_s(name); log_s(" GPT4="); log_x(gptc(4)); log_c(' '); log_x(hall); log_c('\n');
	scr(name, hall); return 0;
}
void hello_main(void)
{
	log_s("M3c cmd18 diag\n");
	rect(0, 0, W, H, BLACK);
	str(8, 4, "J2 PRIME M3C CMD18 DIAG", WHITE, 1);
	int r1 = variant(1, 8); scr("VAR1  ", (u32)r1);
	int r2 = variant(2, 8); scr("VAR2  ", (u32)r2);
	int r3 = variant(1, 1); scr("VAR3  ", (u32)r3);
	int bad = stage17("D:nvram c17 ", 16384, 16384, 4096);
	log_s(bad ? "M3c BERHENTI karena galat\n" : "M3c selesai\n");
	__asm__ volatile("dsb sy");
	log_s("M3c done (WDT akan mereset)\n");
	for (;;) __asm__ volatile("wfi");
}
