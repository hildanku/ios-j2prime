// M1b: bagian bersama shim A32 dan program A64. Tanpa libc.
// Umpan balik tanpa layar: log teks ke zona console ramoops (persistent_ram),
// dibaca dari TWRP lewat /sys/fs/pstore/console-ramoops setelah reset warm.
// Tata letak diturunkan dari fs/pstore/ram.c kernel G532G (lihat
// phase4/M1b-DESIGN.md): zona dump 190 x 4 KiB mulai 0x43f10000, lalu console
// (cprz) di 0x43fce000, ukuran 0x10000. Header: sig 'DBGC', start, size.
#ifndef M1B_COMMON_H
#define M1B_COMMON_H
typedef unsigned int u32; typedef unsigned char u8;

#ifndef RC_BASE
#define RC_BASE   0x43fce000u
#endif
#define RC_SIG    0x43474244u          /* 'DBGC' */
#define RC_CAP    (0x10000u - 12u)
#define STATE_ADDR 0x43f10000u         /* kata status (zona dump 0, kita pakai sendiri) */
#define STATE_MAGIC 0x4a325031u        /* 'J2P1' */
#define MAILBOX   0x43f10010u          /* r0,r1,r2 dari LK dititip shim untuk A64 */
#ifndef WDT_SECONDS
#define WDT_SECONDS 20
#endif
#define RGU       0x10212000u          /* TOPRGU dari device tree HP ini */

#define MMIO32(a) (*(volatile u32 *)(a))
#define RC_HDR    ((volatile u32 *)(RC_BASE))
#define RC_DAT    ((volatile u8 *)(RC_BASE + 12u))

static inline void log_init(void) { RC_HDR[0] = RC_SIG; RC_HDR[1] = 0; RC_HDR[2] = 0; }
static inline void log_c(char c) { u32 n = RC_HDR[2]; if (n < RC_CAP) { RC_DAT[n] = (u8)c; RC_HDR[2] = n + 1; } }
static inline void log_s(const char *s) { while (*s) log_c(*s++); }
static inline void log_x(u32 v) { for (int i = 28; i >= 0; i -= 4) log_c("0123456789abcdef"[(v >> i) & 15]); }
static inline void log_kv(const char *k, u32 v) { log_s(k); log_x(v); log_c('\n'); }

#define WDT_MODE 0x00
#define WDT_LEN  0x04
#define WDT_RST  0x08
#define WDT_SWRST 0x14
#define WDT_KEY_MODE 0x22000000u
#define WDT_M_EN 0x01u
#define WDT_M_EXTEN 0x04u
#define WDT_M_IRQ 0x08u
#define WDT_M_AUTO 0x10u
#define WDT_M_DUAL 0x40u
#define WDT_M_DDR 0x80u

// Aktifkan watchdog supaya macet = reset warm (DRAM dipertahankan).
// Field timeout hanya 11 bit (bit 15:5, 64 tick/dtk): MAKS ~31 detik. Nilai
// lebih besar akan terpotong (90 dtk -> 26 dtk, bug yang ditemukan di M2).
_Static_assert(WDT_SECONDS >= 1 && WDT_SECONDS <= 30, "WDT_SECONDS harus 1..30");
static inline void wdt_kick(void) { MMIO32(RGU + WDT_RST) = 0x1971; }
static inline void wdt_arm(u32 seconds) {
	MMIO32(RGU + WDT_RST) = 0x1971;
	MMIO32(RGU + WDT_LEN) = ((seconds * 64u) << 5) | 0x08u;
	MMIO32(RGU + WDT_RST) = 0x1971;
	u32 m = MMIO32(RGU + WDT_MODE) & 0xffu;
	m &= ~(WDT_M_IRQ | WDT_M_DUAL);
	m |= WDT_KEY_MODE | WDT_M_EXTEN | WDT_M_EN | WDT_M_DDR;
	MMIO32(RGU + WDT_MODE) = m;
}
// Reset warm segera (urutan dari wdt_arch_reset di kernel).
static inline void wdt_reset_now(void) {
	MMIO32(RGU + WDT_RST) = 0x1971;
	u32 m = MMIO32(RGU + WDT_MODE) & 0xffu;
	m &= ~(WDT_M_IRQ | WDT_M_EN | WDT_M_DUAL | WDT_M_AUTO);
	m |= WDT_KEY_MODE | WDT_M_EXTEN | WDT_M_DDR;
	MMIO32(RGU + WDT_MODE) = m;
	for (volatile u32 i = 0; i < 20000; i++) {}
	MMIO32(RGU + WDT_SWRST) = 0x1209;
}
#endif
