// M3: pembaca eMMC minimal (MSDC0, polling PIO) untuk A64 MMU-mati.
// MENUMPANG pada keadaan controller+kartu yang ditinggalkan LK (tidak
// menginisialisasi ulang clock/pin/kartu). Referensi: mt_dump.c kernel G532G
// (simp_msdc_cmd / simp_msdc_pio_read). Hanya BACA; tidak pernah menulis ke kartu.
#ifndef EMMC_H
#define EMMC_H
#include "common.h"
#define MSDC0 0x11230000ul
#define MSDC_CFG     0x00
#define MSDC_IOCON   0x04
#define MSDC_PS      0x08
#define MSDC_INT     0x0c
#define MSDC_INTEN   0x10
#define MSDC_FIFOCS  0x14
#define MSDC_RXDATA  0x1c
#define SDC_CFG      0x30
#define SDC_CMD      0x34
#define SDC_ARG      0x38
#define SDC_STS      0x3c
#define SDC_RESP0    0x40
#define SDC_BLK_NUM  0x50
#define INT_CMDRDY   (1u << 8)
#define INT_CMDTMO   (1u << 9)
#define INT_RSPCRC   (1u << 10)
#define INT_XFER     (1u << 12)
#define INT_DATTMO   (1u << 14)
#define INT_DATCRC   (1u << 15)
#define STS_SDCBUSY  (1u << 0)
#define STS_CMDBUSY  (1u << 1)
#define FIFO_CLR     (1u << 31)
// CMD_RAW(cmd, rsp, dtyp, rw, len, stop) = cmd | rsp<<7 | dtyp<<11 | rw<<13 | len<<16 | stop<<14
#define CMD_RAW(cmd, rsp, dtyp, rw, len, stop) \
	((cmd) | ((rsp) << 7) | ((dtyp) << 11) | ((rw) << 13) | ((len) << 16) | ((stop) << 14))
#define CMD13_RAW CMD_RAW(13, 1, 0, 0, 0, 0)	/* R1 */
#define CMD17_RAW CMD_RAW(17, 1, 1, 0, 512, 0)	/* R1, single block read */

static inline u32 mr(u32 off) { return MMIO32(MSDC0 + off); }
static inline void mw(u32 off, u32 v) { MMIO32(MSDC0 + off) = v; }
// JANGAN memakai counter arch timer (CNTPCT) untuk timeout: pada tahap boot ini counter
// bisa beku (dugaan: CPUXGPT belum dinyalakan; M3 langkah 1 macet karenanya). Semua
// timeout memakai batas jumlah iterasi baca MMIO (tiap baca ~ratusan ns, tanpa cache).
#define SPIN_BUSY  2000000u
#define SPIN_CMD   4000000u
#define SPIN_DATA  8000000u
#define SPIN_SHORT 1000000u

// 0 = ok; 1 = sibuk timeout; 3 = timeout menunggu respons; 4 = respons error
static int emmc_cmd(u32 raw, u32 arg, u32 *resp)
{
	u32 g = SPIN_BUSY;
	while (mr(SDC_STS) & ((raw & 0x7f) == 13 ? STS_CMDBUSY : STS_SDCBUSY))
		if (!--g) return 1;
	mw(MSDC_INT, 0xffffffffu);
	mw(SDC_ARG, arg);
	mw(SDC_CMD, raw);
	u32 st = 0; g = SPIN_CMD;
	while (!(st & (INT_CMDRDY | INT_CMDTMO | INT_RSPCRC))) {
		st = mr(MSDC_INT);
		if (!--g) return 3;
	}
	mw(MSDC_INT, st & (INT_CMDRDY | INT_CMDTMO | INT_RSPCRC));
	if (!(st & INT_CMDRDY)) return 4;
	if (resp) *resp = mr(SDC_RESP0);
	return 0;
}

// Baca 1 sektor (512 B) ke buf[128]. Kartu block-addressed (kapasitas tinggi): arg = LBA.
// 0 = ok; -5 = CRC data; -110 = timeout data; -2 = timeout FIFO; >0 = kode emmc_cmd.
static int emmc_read1(u32 lba, u32 *buf)
{
	mw(MSDC_CFG, mr(MSDC_CFG) | (1u << 3));		/* mode PIO */
	mw(MSDC_FIFOCS, mr(MSDC_FIFOCS) | FIFO_CLR);
	u32 g = SPIN_SHORT;
	while (mr(MSDC_FIFOCS) & FIFO_CLR) if (!--g) break;
	mw(SDC_BLK_NUM, 1);
	u32 resp;
	int e = emmc_cmd(CMD17_RAW, lba, &resp);
	if (e) return e;
	u32 n = 0; g = SPIN_DATA;
	while (n < 128) {
		u32 st = mr(MSDC_INT);
		if (st & INT_DATCRC) { mw(MSDC_INT, st); return -5; }
		if (st & INT_DATTMO) { mw(MSDC_INT, st); return -110; }
		u32 c = mr(MSDC_FIFOCS) & 0xff;
		while (c >= 4 && n < 128) { buf[n++] = mr(MSDC_RXDATA); c -= 4; }
		if (!--g) return -2;
	}
	g = SPIN_SHORT;
	while (!(mr(MSDC_INT) & INT_XFER)) if (!--g) break;
	mw(MSDC_INT, 0xffffffffu);
	return 0;
}
static u32 fnv_words(const u32 *w, u32 n) { u32 h = 2166136261u; for (u32 i = 0; i < n; i++) { h ^= w[i]; h *= 16777619u; } return h; }
#endif
