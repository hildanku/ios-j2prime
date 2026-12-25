#include "common.h"
static inline unsigned long rd_currentel(void){unsigned long v;__asm__ volatile("mrs %0, CurrentEL":"=r"(v));return v;}
static inline unsigned long rd_mpidr(void){unsigned long v;__asm__ volatile("mrs %0, mpidr_el1":"=r"(v));return v;}
static inline unsigned long rd_sctlr1(void){unsigned long v;__asm__ volatile("mrs %0, sctlr_el1":"=r"(v));return v;}
static void band(volatile unsigned long *p, unsigned long v) { for (int i = 0; i < 64800; i++) p[i] = v; }
void hello_main(void)
{
	log_s("A64 ran\n");
	log_kv("CurrentEL=", (u32)rd_currentel());
	log_kv("MPIDR=", (u32)rd_mpidr());
	log_kv("SCTLR_EL1=", (u32)rd_sctlr1());
	volatile unsigned long *fb = (volatile unsigned long *)0x7f900000ul;
	band(fb, 0x00ff000000ff0000ul);
	band(fb + 64800, 0x0000ff000000ff00ul);
	band(fb + 2 * 64800, 0x000000ff000000fful);
	band(fb + 3 * 64800, 0x00ffffff00fffffful);
	log_s("bands drawn, resetting\n");
	__asm__ volatile("dsb sy");
	for (volatile unsigned long i = 0; i < 150000000ul; i++) {}	/* beberapa detik agar pita terlihat */
	wdt_reset_now();
	for (;;) {}
}
