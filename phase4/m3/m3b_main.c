// M3 langkah 2: baca banyak sektor (CMD17 loop dan CMD18), hash tiap region, bandingkan
// di host dengan backup (scripts/expected_m3b.py). Hanya BACA dari kartu.
// Waktu: counter arch timer beku; sebagai diagnostik kita catat CNT GPT1..6 (0x10004000)
// di batas tiap tahap. Galat pertama menghentikan semua tahap dan WDT keras mereset.
#include "emmc.h"
#include "console.h"
#define GPT 0x10004000ul
static u32 gptc(int n) { return MMIO32(GPT + 0x10 * n + 8); }
static void gptlog(const char *tag) {
	log_s("GPT "); log_s(tag);
	for (int n = 1; n <= 6; n++) { log_c(' '); log_x(gptc(n)); }
	log_c('\n');
}
static int row = 2;
static void scr(const char *k, u32 v) {
	char b[9]; hex8(b, v);
	int x = str(8, 8 + row * 20, k, YEL, 1); str(x + 8, 8 + row * 20, b, WHITE, 1); row++;
}
static int stage(const char *name, u32 lba, u32 nsec, int multi, u32 chunk)
{
	// chunk = jumlah sektor per hash yang dicatat (0 = satu hash untuk seluruh region)
	log_s("STAGE "); log_s(name); log_s(multi ? " CMD18" : " CMD17"); log_c('\n');
	gptlog("start");
	u32 done = 0, hall = FNV_INIT;
	if (!chunk) chunk = nsec;
	while (done < nsec) {
		u32 c = nsec - done < chunk ? nsec - done : chunk, h = FNV_INIT;
		int e = emmc_rd(lba + done, c, multi, &h);
		if (e) { log_s("ERR at "); log_x(lba + done); log_s(" code="); log_x((u32)e); log_c('\n'); scr("ERR   ", (u32)e); return -1; }
		if (chunk != nsec) { log_s("H "); log_x(lba + done); log_c(' '); log_x(h); log_c('\n'); }
		hall ^= h; hall *= 16777619u;	/* keterangan: hash gabungan hanya untuk layar */
		done += c;
	}
	gptlog("end");
	log_s("DONE "); log_s(name); log_c(' '); log_x(nsec); log_c(' '); log_x(hall); log_c('\n');
	scr(name, hall);
	return 0;
}
void hello_main(void)
{
	log_s("M3b multi-sector read\n");
	gptlog("boot0");
	for (volatile u32 i = 0; i < 300000; i++) {}
	gptlog("boot1");
	rect(0, 0, W, H, BLACK);
	str(8, 4, "J2 PRIME M3B MULTI READ", WHITE, 1);
	int bad = 0;
	// A: 1 MiB awal, CMD17, hash per 64 sektor (32 hash)
	if (!bad) bad = stage("A:LBA0-2047 ", 0, 2048, 0, 64);
	// B: lk (2 MiB) dengan CMD17, satu hash; C: sama dengan CMD18 (hash harus sama)
	if (!bad) bad = stage("B:lk c17    ", 32768, 4096, 0, 0);
	if (!bad) bad = stage("C:lk c18    ", 32768, 4096, 1, 0);
	// D: nvram (8 MiB) dengan CMD18, hash per 4096 sektor (2 MiB)
	if (!bad) bad = stage("D:nvram c18 ", 16384, 16384, 1, 4096);
	log_s(bad ? "M3b BERHENTI karena galat\n" : "M3b selesai\n");
	scr("STATUS", (u32)bad);
	__asm__ volatile("dsb sy");
	log_s("M3b done (WDT akan mereset)\n");
	for (;;) __asm__ volatile("wfi");
}
