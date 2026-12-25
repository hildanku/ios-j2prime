// M3 langkah 1: uji baca eMMC. Baca LBA 0..15, log hash FNV tiap sektor (bandingkan
// dengan backups/.../mmcblk0_first1MiB.bin di host), tampilkan LBA1 di layar.
#include "emmc.h"
#include "console.h"
static u32 sec[128];
static void kv(int row, const char *k, u32 v) {
	char b[9]; hex8(b, v);
	int x = str(8, 8 + row * 20, k, YEL, 1); str(x + 8, 8 + row * 20, b, WHITE, 1);
}
void hello_main(void)
{
	log_s("M3 emmc test\n");
	u32 cfg = mr(MSDC_CFG), iocon = mr(MSDC_IOCON), ps = mr(MSDC_PS), sdc = mr(SDC_CFG), sts = mr(SDC_STS);
	log_kv("MSDC_CFG=", cfg); log_kv("IOCON=", iocon); log_kv("PS=", ps); log_kv("SDC_CFG=", sdc); log_kv("SDC_STS=", sts);
	u32 r13 = 0; int e13 = emmc_cmd(CMD13_RAW, 0x10000u, &r13);
	log_kv("CMD13 err=", (u32)e13); log_kv("CMD13 R1=", r13);

	rect(0, 0, W, H, BLACK);
	str(8, 4, "J2 PRIME M3 EMMC READ TEST", WHITE, 1);
	kv(2, "CFG   ", cfg); kv(3, "IOCON ", iocon); kv(4, "SDCCFG", sdc);
	kv(5, "CMD13E", (u32)e13); kv(6, "R1    ", r13);
	u32 lba1[128]; int ok = 0; u32 first_err = 0;
	for (u32 l = 0; l < 16; l++) {
		int e = emmc_read1(l, sec);
		u32 h = fnv_words(sec, 128);
		log_s("LBA"); log_x(l); log_s(" err="); log_x((u32)e); log_s(" fnv="); log_x(h); log_c('\n');
		if (e == 0) ok++; else if (!first_err) first_err = (u32)e;
		if (l == 1) for (int i = 0; i < 128; i++) lba1[i] = sec[i];
	}
	log_kv("sektor ok=", (u32)ok); log_kv("first_err=", first_err);
	kv(15, "OK    ", (u32)ok); kv(16, "ERR1  ", first_err);
	str(8, 8 + 18 * 20, "LBA1 WORDS 0-7:", YEL, 1);
	for (int i = 0; i < 8; i++) { char b[9]; hex8(b, lba1[i]); str(8 + (i % 4) * 9 * 8 + (i % 4) * 8, 8 + (19 + i / 4) * 20, b, WHITE, 1); }
	for (int i = 0; i < 8; i++) log_kv("LBA1 w=", lba1[i]);
	__asm__ volatile("dsb sy");
	unsigned long t0 = ticks();
	while (ticks() - t0 < 25 * 1000 * TICKS_PER_MS) wdt_kick();	/* ~25 dtk agar bisa dilihat */
	log_s("M3 done\n");
	wdt_reset_now();
	for (;;) {}
}
