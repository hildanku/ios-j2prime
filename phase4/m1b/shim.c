#include "common.h"
// Jalur A (pertama): catat log, pasang watchdog, set kata status, SMC ke AArch64.
// Jalur B (setelah reset warm): hapus kata status, lanjut ke zImage TWRP.
#define TWRP_ZIMAGE 0x40024000u
void shim_main(u32 r0, u32 r1, u32 r2)
{
	if (MMIO32(STATE_ADDR) == STATE_MAGIC) {	/* jalur B */
		MMIO32(STATE_ADDR) = 0;
		__asm__ volatile("dsb");
		register u32 a0 __asm__("r0") = r0;
		register u32 a1 __asm__("r1") = r1;
		register u32 a2 __asm__("r2") = r2;
		__asm__ volatile("bx %3" :: "r"(a0), "r"(a1), "r"(a2), "r"(TWRP_ZIMAGE));
		for (;;) {}
	}
	log_init();
	log_s("J2P-M1B\nshim A32 ran\n");
	log_kv("lk r0=", r0); log_kv("lk r1=", r1); log_kv("lk r2=", r2);
	volatile u32 *fb = (volatile u32 *)0x7f900000u;
	for (u32 i = 0; i < 96u * 540u; i++) fb[i] = 0x00ff00ffu;	/* garis magenta */
	MMIO32(MAILBOX) = r0; MMIO32(MAILBOX + 4) = r1; MMIO32(MAILBOX + 8) = r2;
	wdt_arm(WDT_SECONDS);
	MMIO32(STATE_ADDR) = STATE_MAGIC;
	__asm__ volatile("dsb");
	register u32 s0 __asm__("r0") = 0x82000200u;	/* MTK_SIP_KERNEL_BOOT_AARCH32 */
	register u32 s1 __asm__("r1") = 0x40008000u;	/* mulai AArch64 */
	__asm__ volatile("smc #0" : "+r"(s0), "+r"(s1) :: "r2", "r3", "memory");
	log_kv("SMC returned r0=", s0);			/* hanya bila gagal */
	log_s("resetting\n");
	__asm__ volatile("dsb");
	wdt_reset_now();
	for (;;) {}
}
