// M2: konsol teks + uji geometri layar. Berjalan di AArch64/EL2, MMU mati
// (akses harus sejajar). Menggambar ke TIGA buffer yang mungkin (3 x 540x960x4
// mulai 0x7f900000) karena belum diketahui buffer mana yang dipindai panel.
#include "common.h"
#include "font.h"
#define W 540
#define H 960
#define FBSZ (W * H * 4u)
#define FB0  0x7f900000ul
#define NBUF 3
#define BLACK 0xff000000u
#define WHITE 0xffffffffu
#define YEL   0xffffff00u
#define RED   0xffff0000u
#define GRN   0xff00ff00u
#define BLU   0xff0000ffu

static void px(int x, int y, u32 c) {
	if (x < 0 || y < 0 || x >= W || y >= H) return;
	for (unsigned k = 0; k < NBUF; k++)
		((volatile u32 *)(FB0 + k * FBSZ))[y * W + x] = c;
}
static void rect(int x0, int y0, int w, int h, u32 c) {
	for (int y = y0; y < y0 + h; y++) for (int x = x0; x < x0 + w; x++) px(x, y, c);
}
static void chr(int x0, int y0, char ch, u32 fg, int sc) {
	if (ch < 0x20 || ch > 0x7e) ch = '?';
	const unsigned char *g = font8x16[ch - 0x20];
	for (int gy = 0; gy < 16; gy++) for (int gx = 0; gx < 8; gx++)
		if (g[gy] & (0x80 >> gx))
			for (int sy = 0; sy < sc; sy++) for (int sx = 0; sx < sc; sx++)
				px(x0 + gx * sc + sx, y0 + gy * sc + sy, fg);
}
static int str(int x, int y, const char *s, u32 fg, int sc) {
	while (*s) { chr(x, y, *s++, fg, sc); x += 8 * sc; }
	return x;
}
static void hex8(char *b, u32 v) { for (int i = 0; i < 8; i++) b[i] = "0123456789ABCDEF"[(v >> (28 - 4 * i)) & 15]; b[8] = 0; }
static void line_kv(int row, const char *k, u32 v) {
	char b[9]; hex8(b, v);
	int x = str(16, 40 + row * 36, k, YEL, 2);
	str(x, 40 + row * 36, b, WHITE, 2);
}
static inline unsigned long rd_el(void){unsigned long v;__asm__ volatile("mrs %0, CurrentEL":"=r"(v));return v;}
static inline unsigned long rd_mpidr(void){unsigned long v;__asm__ volatile("mrs %0, mpidr_el1":"=r"(v));return v;}
static inline unsigned long rd_frq(void){unsigned long v;__asm__ volatile("mrs %0, cntfrq_el0":"=r"(v));return v;}
static inline unsigned long rd_cnt(void){unsigned long v;__asm__ volatile("isb\n mrs %0, cntpct_el0":"=r"(v));return v;}

void hello_main(void)
{
	u32 r0 = MMIO32(MAILBOX), r1 = MMIO32(MAILBOX + 4), r2 = MMIO32(MAILBOX + 8);
	unsigned long frq = rd_frq();
	log_s("M2 A64 ran\n"); log_kv("CNTFRQ=", (u32)frq);

	rect(0, 0, W, H, BLACK);
	for (int i = 0; i < 3; i++) {			/* bingkai 3 px */
		rect(i, 0, 1, H, WHITE); rect(W - 1 - i, 0, 1, H, WHITE);
		rect(0, i, W, 1, WHITE); rect(0, H - 1 - i, W, 1, WHITE);
	}
	for (int x = 0; x < W; x += 60) rect(x, 4, 1, (x % 120) ? 10 : 20, WHITE);	/* penggaris atas */
	for (int y = 0; y < H; y += 60) rect(4, y, (y % 120) ? 10 : 20, 1, WHITE);	/* penggaris kiri */

	str(16, 40 - 36 + 4, "J2 PRIME AARCH64", WHITE, 2);
	line_kv(1, "EL      ", (u32)(rd_el() >> 2));
	line_kv(2, "MPIDR   ", (u32)rd_mpidr());
	line_kv(3, "LK R1   ", r1);
	line_kv(4, "LK R2   ", r2);
	line_kv(5, "LK R0   ", r0);
	line_kv(6, "CNTFRQ  ", (u32)frq);
	str(16, 40 + 8 * 36, "TEXT 1X SCALE:", YEL, 1);
	str(16, 40 + 8 * 36 + 20, "THE QUICK BROWN FOX 0123456789", WHITE, 1);
	str(16, 40 + 9 * 36 + 20, "TEXT 3X:", YEL, 1);
	str(16, 40 + 9 * 36 + 40, "ABC 123", WHITE, 3);
	rect(40,  760, 110, 80, RED); rect(160, 760, 110, 80, GRN);
	rect(280, 760, 110, 80, BLU); rect(400, 760, 110, 80, WHITE);
	str(40, 850, "RED  GRN  BLU  WHT (dword ARGB)", YEL, 1);
	str(16, 905, "M2 CONSOLE DONE - RESET SOON", WHITE, 1);
	__asm__ volatile("dsb sy");
	log_s("M2 drawn\n");

	unsigned long t0 = rd_cnt(), f = frq ? frq : 13000000ul;
	unsigned long idle = 0, last = t0;
	for (;;) {					/* ~45 dtk agar bisa dilihat; WDT jadi jaring pengaman */
		wdt_kick();					/* perpanjang WDT selama kita masih hidup */
		unsigned long now = rd_cnt();
		if (now - t0 >= f * 45ul) break;
		if (now == last) { if (++idle > 400000000ul) break; } else { idle = 0; last = now; }
	}
	log_s("M2 reset\n");
	wdt_reset_now();
	for (;;) {}
}
