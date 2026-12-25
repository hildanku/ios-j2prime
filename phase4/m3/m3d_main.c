// M3 langkah 3: loader tahap-2 (uji). Baca pack J2PK dari awal partisi cache (p27, LBA 6701056),
// muat tiap entri ke RAM (CMD17 per sektor langsung ke alamat muat), verifikasi FNV dari RAM,
// log + layar. Hanya BACA kartu. Alamat muat uji 0x60000000 (RAM bebas; XNU nanti beda).
#include "emmc.h"
#include "console.h"
#define PACK_LBA 6701056u
#define GPT 0x10004000ul
static u32 gptc(void) { return MMIO32(GPT + 0x40 + 8); }
static int row = 2;
static void scr(const char *k, u32 v) {
	char b[9]; hex8(b, v);
	int x = str(8, 8 + row * 20, k, YEL, 1); str(x + 8, 8 + row * 20, b, WHITE, 1); row++;
}
static u32 sec[128];
static u32 fnv_mem(const volatile u32 *p, u32 n) { u32 h = FNV_INIT; for (u32 i = 0; i < n; i++) { h ^= p[i]; h *= 16777619u; } return h; }
void hello_main(void)
{
	log_s("M3d loader test\n");
	rect(0, 0, W, H, BLACK);
	str(8, 4, "J2 PRIME M3D LOADER TEST", WHITE, 1);
	int e = emmc_read1(PACK_LBA, sec);
	log_kv("hdr read err=", (u32)e);
	if (e) { scr("HDRERR", (u32)e); goto done; }
	log_kv("magic=", sec[0]); log_kv("ver=", sec[1]); u32 n = sec[2]; log_kv("n=", n);
	if (sec[0] != 0x4b50324au /* 'J2PK' LE */ || sec[1] != 1 || n == 0 || n > 14) { log_s("header tidak valid\n"); scr("BADHDR", sec[0]); goto done; }
	// tabel entri bisa melewati 512 B? maks 14 entri*32=448 B + 16 B: muat di sektor 0
	u32 tab[120]; for (u32 i = 0; i < 120; i++) tab[i] = sec[4 + i];
	u32 th = FNV_INIT; u32 tw = (n * 32) / 4; for (u32 i = 0; i < tw; i++) { th ^= tab[i]; th *= 16777619u; }
	log_kv("tabel fnv hit=", th); log_kv("tabel fnv hdr=", sec[3]);
	if (th != sec[3]) { log_s("fnv tabel salah\n"); scr("BADTAB", th); goto done; }
	int bad = 0;
	for (u32 i = 0; i < n; i++) {
		const u32 *en = &tab[i * 8];
		u32 off = en[2], nsec = en[3], size = en[4], load = en[5], want = en[6];
		log_s("ENTRY "); log_c((char)(en[0] & 0xff)); log_c((char)(en[0] >> 8 & 0xff)); log_c((char)(en[0] >> 16 & 0xff)); log_c((char)(en[0] >> 24 & 0xff));
		log_s(" off="); log_x(off); log_s(" nsec="); log_x(nsec); log_s(" size="); log_x(size); log_s(" load="); log_x(load); log_c('\n');
		u32 t0 = gptc(); int err = 0;
		for (u32 s = 0; s < nsec; s++) {
			err = emmc_read1(PACK_LBA + off + s, (u32 *)(unsigned long)(load + s * 512));
			if (err) { log_s("ERR sektor "); log_x(s); log_s(" code="); log_x((u32)err); log_c('\n'); break; }
			if (!((s + 1) & 63)) wdt_kick();
		}
		u32 t1 = gptc();
		log_kv("load ticks GPT4=", t1 - t0);
		if (err) { bad = 1; break; }
		__asm__ volatile("dsb sy");
		u32 got = fnv_mem((const volatile u32 *)(unsigned long)load, (size + 3) / 4);
		log_kv("fnv hit=", got); log_kv("fnv hdr=", want);
		if (got != want) bad = 1;
		scr(got == want ? "OK    " : "MISS  ", got);
	}
	log_s(bad ? "M3d GAGAL\n" : "M3d OK\n");
	scr("STATUS", (u32)bad);
done:
	__asm__ volatile("dsb sy");
	log_s("M3d done (WDT akan mereset)\n");
	for (;;) __asm__ volatile("wfi");
}
