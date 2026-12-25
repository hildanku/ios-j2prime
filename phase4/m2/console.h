// Konsol teks framebuffer 540x960 ARGB8888 untuk A64, MMU mati (akses sejajar).
// Terbukti di HP ini (M2): scanout = layer 3 OVL0, ADDR 0x7fafe000, PITCH 2160 B
// (540 px) -> lihat phase4/M2-RESULT.md. Butuh common.h dan font.h.
#ifndef CONSOLE_H
#define CONSOLE_H
#include "font.h"
#define W 540
#define H 960
#define FBSZ (W * H * 4u)
#ifndef FB0
#define FB0  0x7fafe000ul   /* buffer layer 3 OVL0 (yang terlihat), pitch 2160 B = 540 px */
#endif
#ifndef NBUF
#define NBUF 1
#endif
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

#endif
