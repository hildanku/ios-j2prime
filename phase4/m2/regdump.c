// M2c: hanya BACA register display yang diprogram LK, catat ke ramoops, reset.
// OVL0 0x14007000, RDMA0 0x14008000 (tabel ddp_reg_pa_base kernel G532G).
// Tiap nilai dicatat segera setelah dibaca: bila bus macet, baris terakhir
// menunjukkan register penyebabnya (WDT 20 dtk lalu mereset).
#include "common.h"
#define OVL0  0x14007000u
#define RDMA0 0x14008000u
static void rd(const char *name, unsigned long addr) { log_s(name); log_c('='); log_x(MMIO32(addr)); log_c('\n'); }
void hello_main(void)
{
	log_s("M2c A64 ran\n");
	rd("OVL_EN        ", OVL0 + 0x00c);
	rd("OVL_ROI_SIZE  ", OVL0 + 0x020);
	rd("OVL_DATAPATH  ", OVL0 + 0x024);
	rd("OVL_SRC_CON   ", OVL0 + 0x02c);
	for (int l = 0; l < 4; l++) {		/* tiap layer: +0x20 (CON/SRC_SIZE/OFFSET/PITCH), ADDR +0xf40+0x20*l */
		log_s("-- layer "); log_c('0' + l); log_c('\n');
		rd("  CON         ", OVL0 + 0x030 + 0x20 * l);
		rd("  SRC_SIZE    ", OVL0 + 0x038 + 0x20 * l);
		rd("  OFFSET      ", OVL0 + 0x03c + 0x20 * l);
		rd("  PITCH       ", OVL0 + 0x044 + 0x20 * l);
		rd("  ADDR        ", OVL0 + 0xf40 + 0x20 * l);
	}
	rd("RDMA_GLOBAL   ", RDMA0 + 0x010);
	rd("RDMA_SIZE0    ", RDMA0 + 0x014);
	rd("RDMA_SIZE1    ", RDMA0 + 0x018);
	rd("RDMA_MEM_CON  ", RDMA0 + 0x024);
	rd("RDMA_PITCH    ", RDMA0 + 0x02c);
	rd("RDMA_START    ", RDMA0 + 0xf00);
	log_s("M2c done\n");
	__asm__ volatile("dsb sy");
	wdt_reset_now();
	for (;;) {}
}
