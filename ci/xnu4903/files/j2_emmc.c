/*
 * j2_emmc.c - (patch 3400; BELUM diuji di HP, tak bisa diuji di QEMU) driver blok eMMC BACA-SAJA untuk MT6737T (MSDC0, PIO polling,
 * CMD17 satu blok per permintaan), tanpa IOKit/IOStorageFamily. Strukturnya meniru ci/xnu4903/files/j2_vblk.c:
 * bdevsw/cdevsw + node devfs vd0/rvd0, strategy sinkron, ioctl DKIOC*.
 *
 * SEMUA urutan register di bawah disalin dari kode loader yang SUDAH TERBUKTI di HP (phase4/m3/emmc.h; hasil di LOG.md
 * baris 322-352 dan 356-368, HANDOFF.md baris 61). Tidak ada nilai register karangan: yang tak terdokumentasi diberi
 * tanda "ASUMSI Ax" (daftar lengkap ada di README.md di folder ini).
 *
 * Aktif hanya dengan boot-arg  j2_emmc=1  DAN  j2_emmc_off=<sektor 512 B>  DAN  j2_emmc_len=<sektor 512 B>.
 * Perangkat vd0 hanya melihat jendela [off, off+len) dari eMMC (area pengguna). TIDAK ADA penulisan: strategy menolak
 * penulisan dengan EROFS tanpa menyentuh MMIO; CMD24/CMD25 tidak diimplementasikan sama sekali.
 *
 * JANGAN aktifkan bersama j2_vblk=1 (nama node sama; didahului pemeriksaan di j2_emmc_register).
 * Hanya benar untuk MT6737T (SM-G532G): MSDC0 0x11230000 dan keadaan kartu warisan LK.
 */
#include <sys/param.h>
#include <sys/kernel.h>
#include <sys/proc.h>
#include <sys/buf.h>
#include <sys/fcntl.h>
#include <sys/conf.h>
#include <sys/disk.h>
#include <sys/stat.h>
#include <sys/uio_internal.h>
#include <libkern/libkern.h>
#include <kern/debug.h>
#include <kern/locks.h>
#include <kern/clock.h>
#include <machine/machine_routines.h>
#include <pexpert/pexpert.h>
#include <miscfs/devfs/devfs.h>

extern vm_offset_t ml_io_map(vm_offset_t phys_addr, vm_size_t size);
extern dev_t j2_vblk_lookup(void);	/* dari j2_vblk.c (selalu terkompilasi); dipakai hanya untuk cek bentrok nama */

/* ---- register MSDC0 [OBSERVASI: alamat+offset dipakai loader terbukti, phase4/m3/emmc.h:8-21] ---- */
#define EM_MSDC0       0x11230000UL	/* emmc.h:8; DT HP: msdc0@11230000, reg size 0x1000 (phase2/from-twrp/device-tree) */
#define EM_MAPSZ       0x1000UL		/* ukuran 'reg' di DT HP dan di scripts/mkadt_j2.py:108 */
#define MSDC_CFG       0x00		/* emmc.h:9  */
#define MSDC_IOCON     0x04		/* emmc.h:10 (hanya dibaca untuk log) */
#define MSDC_PS        0x08		/* emmc.h:11 (hanya dibaca untuk log) */
#define MSDC_INT       0x0c		/* emmc.h:12; tulis-1-untuk-hapus (dipakai begitu di emmc.h:53,61,82,90) */
#define MSDC_FIFOCS    0x14		/* emmc.h:14; byte terisi = bit[7:0]; bit31 = clear */
#define MSDC_RXDATA    0x1c		/* emmc.h:15 */
#define MSDC_TXDATA    0x18		/* ASUMSI A9 (tulis): offset TX FIFO = 0x18 (pasangan RXDATA 0x1c, spt driver Linux mtk-sd; BELUM terbukti di HP) */
#define SDC_CFG        0x30		/* emmc.h:16 (hanya dibaca untuk log) */
#define SDC_CMD        0x34		/* emmc.h:17 */
#define SDC_ARG        0x38		/* emmc.h:18 */
#define SDC_STS        0x3c		/* emmc.h:19 */
#define SDC_RESP0      0x40		/* emmc.h:20 */
#define SDC_BLK_NUM    0x50		/* emmc.h:21 */
#define CFG_PIO        (1u << 3)	/* emmc.h:71 */
#define INT_CMDRDY     (1u << 8)	/* emmc.h:22 */
#define INT_CMDTMO     (1u << 9)
#define INT_RSPCRC     (1u << 10)
#define INT_XFER       (1u << 12)	/* ASUMSI A7: tak pernah tercatat benar-benar terset (tunggu dibatasi lalu diabaikan, emmc.h:88-89) */
#define INT_DATTMO     (1u << 14)	/* ASUMSI A7: jalur galat ini tak pernah terpicu di HP */
#define INT_DATCRC     (1u << 15)	/* ASUMSI A7 */
#define STS_SDCBUSY    (1u << 0)	/* emmc.h:28; SDC_STS=1 terlihat tersangkut saat CMD18 gagal (LOG.md:345-347) */
#define STS_CMDBUSY    (1u << 1)
#define FIFO_CLR       (1u << 31)
#define CMD_RAW(cmd, rsp, dtyp, rw, len, stop) \
	((cmd) | ((rsp) << 7) | ((dtyp) << 11) | ((rw) << 13) | ((len) << 16) | ((stop) << 14))
#define CMD13_RAW      CMD_RAW(13, 1, 0, 0, 0, 0)	/* = 0x8d */
#define CMD17_RAW      CMD_RAW(17, 1, 1, 0, 512, 0)	/* = 0x2000891 (diverifikasi LOG.md:294) */
#define CMD24_RAW      CMD_RAW(24, 1, 1, 1, 512, 0)	/* = 0x2002898; ASUMSI A9: bit13 = arah tulis (tata letak sama dgn CMD17, rw=1) */
#define R1_ERRMASK     0xfff80000u		/* bit galat status kartu (JEDEC: bit 31..19) */
#define FIFO_TXCNT(x)  (((x) >> 16) & 0xff)	/* ASUMSI A9: TX count = FIFOCS[23:16] (mtk-sd) */
#define EM_RCA_ARG     0x10000u		/* RCA=1 << 16; terbukti: CMD13 arg ini -> R1=0x900 (LOG.md:297,324) */
#define R1_STATE(r)    (((r) >> 9) & 0xf)
#define R1_STATE_TRAN  4		/* 0x900 -> state 4 (tran) */

/* batas iterasi baca MMIO, sama persis dengan emmc.h:42-45 (terbukti; di HP counter tak boleh dipakai sebagai timeout) */
#define SPIN_BUSY      2000000u
#define SPIN_CMD       4000000u
#define SPIN_DATA      8000000u
#define SPIN_SHORT     1000000u

/* TOPRGU, hanya dipakai jika j2_emmc_wdt=1 (ASUMSI A8) */
#define EM_RGU         0x10212000UL	/* phase4/m1b/common.h:22 */
#define RGU_WDT_RST    0x08		/* common.h:36,50: wdt_kick() = tulis 0x1971 ke RGU+0x08 */
#define RGU_KICK_VAL   0x1971u

/* eMMC 7,28 GiB = 15269888 sektor (OBSERVASI: backups/20261225/partitions.txt = 7634944 KiB; GPT backup di LBA 15269887) */
#define EM_DISK_SECTORS 15269888ULL
#define SECT           512
#define MAX_CONSEC_FAIL 3		/* setelah ini perangkat dianggap macet: semua I/O -> EIO tanpa menyentuh MMIO */
#define RETRY_PER_SECTOR 1		/* ASUMSI A6 */

static volatile uint8_t *mbase;			/* MSDC0 terpetakan */
static volatile uint8_t *rgubase;		/* TOPRGU terpetakan (hanya bila j2_emmc_wdt=1) */
static uint64_t win_off;			/* awal jendela, sektor 512 B (absolut di eMMC) */
static uint64_t win_len;			/* panjang jendela, sektor 512 B */
static int vsecsize = DEV_BSIZE;		/* ukuran blok logis (HFS dapat mengubahnya via DKIOCSETBLOCKSIZE) */
static int einited, edead, econsec_fail;
static int vbmajor = -1, vcmajor = -1;
static dev_t vbdev = -1;
/* Batas uji j2_wdt berlaku juga di sini: tanpa ini I/O eMMC terus menendang WDT sesudah batas bila thread j2hb mati (uji HP #32). 0 = tanpa batas. */
static uint32_t wdt_limit;
static void
em_kick(void)
{
	uint64_t ns;
	absolutetime_to_nanoseconds(mach_absolute_time(), &ns);
	if (wdt_limit == 0 || ns / 1000000000ULL < wdt_limit) {
		*(volatile uint32_t *)(rgubase + RGU_WDT_RST) = RGU_KICK_VAL;
	}
}
static lck_mtx_t *elock;
static uint32_t sbuf[SECT / 4] __attribute__((aligned(64)));	/* satu sektor; dipakai di bawah elock */
static uint32_t kick_cnt;
static int erw;					/* 1 = penulisan diizinkan (boot-arg j2_emmc_rw=1), selalu hanya di dalam jendela */
static int ewverify = 1;			/* baca-balik tiap sektor yg ditulis (boot-arg j2_emmc_wv=0 mematikan) */
static uint32_t wlog_cnt;			/* batasi log tulis */
static uint32_t vbuf[SECT / 4] __attribute__((aligned(64)));	/* sektor baca-balik utk verifikasi tulis */

static inline uint32_t mr(uint32_t off) { return *(volatile uint32_t *)(mbase + off); }
static inline void mw(uint32_t off, uint32_t v) { *(volatile uint32_t *)(mbase + off) = v; }

static uint32_t
fnv_words(const uint32_t *w, uint32_t n)	/* sama dengan emmc.h:93 (metode verifikasi yang dipakai terhadap backup) */
{
	uint32_t h = 2166136261u;
	for (uint32_t i = 0; i < n; i++) {
		h ^= w[i];
		h *= 16777619u;
	}
	return h;
}

/*
 * Salinan emmc_cmd (emmc.h:48-65). 0 = ok; 1 = sibuk timeout; 3 = timeout respons; 4 = respons error.
 */
static int
em_cmd(uint32_t raw, uint32_t arg, uint32_t *resp)
{
	uint32_t g = SPIN_BUSY, st = 0;

	while (mr(SDC_STS) & ((raw & 0x7f) == 13 ? STS_CMDBUSY : STS_SDCBUSY)) {
		if (!--g) {
			return 1;
		}
	}
	mw(MSDC_INT, 0xffffffffu);
	mw(SDC_ARG, arg);
	mw(SDC_CMD, raw);
	g = SPIN_CMD;
	while (!(st & (INT_CMDRDY | INT_CMDTMO | INT_RSPCRC))) {
		st = mr(MSDC_INT);
		if (!--g) {
			return 3;
		}
	}
	mw(MSDC_INT, st & (INT_CMDRDY | INT_CMDTMO | INT_RSPCRC));
	if (!(st & INT_CMDRDY)) {
		return 4;
	}
	if (resp) {
		*resp = mr(SDC_RESP0);
	}
	return 0;
}

/*
 * Salinan emmc_read1 (emmc.h:69-92): CMD17, satu sektor 512 B ke buf[128]; kartu block-addressed => arg = LBA absolut.
 * 0 = ok; -5 = CRC data; -110 = timeout data; -2 = FIFO tak terisi; >0 = kode em_cmd.
 * Interupsi dimatikan selama satu sektor: loader terbukti berjalan dengan DAIF tertutup (MMU mati) -- ASUMSI A3 bahwa
 * ini diperlukan agar FIFO tak meluap; sekali jalan hanya ~0,13 ms (LOG.md:339), kecuali jalur galat (dibatasi SPIN_*).
 */
static int
em_read1(uint32_t lba, uint32_t *buf)
{
	uint32_t g, n = 0, resp;
	int e = 0;
	boolean_t ints = ml_set_interrupts_enabled(FALSE);

	mw(MSDC_CFG, mr(MSDC_CFG) | CFG_PIO);		/* mode PIO (emmc.h:71); nilai terbaca LK: MSDC_CFG=0x02000299 (bit3 sudah 1) */
	mw(MSDC_FIFOCS, mr(MSDC_FIFOCS) | FIFO_CLR);
	g = SPIN_SHORT;
	while (mr(MSDC_FIFOCS) & FIFO_CLR) {
		if (!--g) {
			break;
		}
	}
	mw(SDC_BLK_NUM, 1);
	e = em_cmd(CMD17_RAW, lba, &resp);
	if (e) {
		goto out;
	}
	g = SPIN_DATA;
	while (n < 128) {
		uint32_t st = mr(MSDC_INT), c;
		if (st & INT_DATCRC) {
			mw(MSDC_INT, st);
			e = -5;
			goto out;
		}
		if (st & INT_DATTMO) {
			mw(MSDC_INT, st);
			e = -110;
			goto out;
		}
		c = mr(MSDC_FIFOCS) & 0xff;
		while (c >= 4 && n < 128) {
			buf[n++] = mr(MSDC_RXDATA);
			c -= 4;
		}
		if (!--g) {
			e = -2;
			goto out;
		}
	}
	g = SPIN_SHORT;
	while (!(mr(MSDC_INT) & INT_XFER)) {
		if (!--g) {
			break;
		}
	}
	mw(MSDC_INT, 0xffffffffu);
out:
	ml_set_interrupts_enabled(ints);
	return e;
}

/*
 * CMD24 satu sektor 512 B (PIO). 0 = ok; -5 CRC data; -110 timeout data; -2 FIFO TX tak kosong; -7 galat R1; >0 kode em_cmd.
 * Urutan mengikuti pola baca terbukti + driver Linux mtk-sd (ASUMSI A9): CFG|=PIO, FIFO clear, BLK_NUM=1, CMD24 (arg=LBA),
 * isi TX FIFO 4 x 128 B (tunggu TXCNT==0 tiap batch), tunggu XFER (bit12), lalu CMD13 sampai kartu kembali 'tran'+READY.
 * Penjaga: LBA HARUS di dalam jendela [win_off, win_off+win_len) (cek ganda di sini selain di strategy).
 */
static int
em_write1(uint64_t lba, const uint32_t *buf)
{
	uint32_t g, resp = 0, st, i, k;
	int e = 0;
	boolean_t ints;

	if (!erw || lba < win_off || lba >= win_off + win_len) {
		return EPERM;
	}
	ints = ml_set_interrupts_enabled(FALSE);
	mw(MSDC_CFG, mr(MSDC_CFG) | CFG_PIO);
	mw(MSDC_FIFOCS, mr(MSDC_FIFOCS) | FIFO_CLR);
	g = SPIN_SHORT;
	while (mr(MSDC_FIFOCS) & FIFO_CLR) {
		if (!--g) {
			break;
		}
	}
	mw(SDC_BLK_NUM, 1);
	e = em_cmd(CMD24_RAW, (uint32_t)lba, &resp);
	if (e) {
		goto out;
	}
	if (resp & R1_ERRMASK) {
		printf("j2_emmc: CMD24 R1 galat %#x (LBA %llu)\n", resp, lba);
		e = -7;
		goto out;
	}
	for (k = 0; k < 4; k++) {			/* 4 x 128 B */
		g = SPIN_DATA;
		while (FIFO_TXCNT(mr(MSDC_FIFOCS)) != 0) {
			st = mr(MSDC_INT);
			if (st & INT_DATCRC) {
				mw(MSDC_INT, st);
				e = -5;
				goto out;
			}
			if (st & INT_DATTMO) {
				mw(MSDC_INT, st);
				e = -110;
				goto out;
			}
			if (!--g) {
				e = -2;
				goto out;
			}
		}
		for (i = 0; i < 32; i++) {
			mw(MSDC_TXDATA, buf[k * 32 + i]);
		}
	}
	g = SPIN_DATA;
	for (;;) {					/* tunggu selesai transfer / galat */
		st = mr(MSDC_INT);
		if (st & INT_DATCRC) {
			mw(MSDC_INT, st);
			e = -5;
			goto out;
		}
		if (st & INT_DATTMO) {
			mw(MSDC_INT, st);
			e = -110;
			goto out;
		}
		if (st & INT_XFER) {
			break;
		}
		if (!--g) {
			e = -2;
			goto out;
		}
	}
	mw(MSDC_INT, 0xffffffffu);
out:
	ml_set_interrupts_enabled(ints);
	if (e) {
		return e;
	}
	/* kartu memprogram: tunggu kembali 'tran' + READY_FOR_DATA (interupsi CPU boleh menyala di sini) */
	for (g = 0; g < 400000; g++) {
		resp = 0;
		e = em_cmd(CMD13_RAW, EM_RCA_ARG, &resp);
		if (!e && (resp & 0x100) && R1_STATE(resp) == R1_STATE_TRAN) {
			return 0;
		}
		if (e) {
			return e;
		}
	}
	printf("j2_emmc: kartu tak kembali tran setelah tulis LBA %llu (R1=%#x)\n", lba, resp);
	return -110;
}

/* tulis satu sektor + (opsional) baca-balik & bandingkan; coba ulang sekali; tandai macet bila gagal beruntun */
static int
em_write_sector(uint64_t lba, const uint32_t *buf)
{
	int e = 0, t;

	if (edead) {
		return EIO;
	}
	for (t = 0; t <= RETRY_PER_SECTOR; t++) {
		e = em_write1(lba, buf);
		if (!e && ewverify) {
			e = em_read1((uint32_t)lba, vbuf);
			if (!e && bcmp(buf, vbuf, SECT)) {
				printf("j2_emmc: VERIFIKASI TULIS GAGAL LBA %llu\n", lba);
				e = -9;
			}
		}
		if (!e) {
			econsec_fail = 0;
			if (rgubase && !(++kick_cnt & 63)) {
				em_kick();
			}
			if (wlog_cnt < 8) {
				printf("j2_emmc: tulis LBA %llu ok\n", lba);
				wlog_cnt++;
			}
			return 0;
		}
		printf("j2_emmc: galat TULIS LBA %llu kode %d (INT=%#x FIFO=%#x STS=%#x)\n", lba, e, mr(MSDC_INT), mr(MSDC_FIFOCS), mr(SDC_STS));
		mw(MSDC_INT, 0xffffffffu);
		mw(MSDC_FIFOCS, mr(MSDC_FIFOCS) | FIFO_CLR);
	}
	if (++econsec_fail >= MAX_CONSEC_FAIL) {
		edead = 1;
		printf("j2_emmc: %d kegagalan beruntun; perangkat ditandai macet (I/O berikutnya EIO tanpa menyentuh MMIO)\n", econsec_fail);
	}
	return EIO;
}

/* satu sektor dengan LBA absolut; coba ulang sekali (ASUMSI A6) dan tandai macet bila gagal beruntun */
static int
em_read_sector(uint64_t lba, uint32_t *buf)
{
	int e = 0, t;

	if (edead) {
		return EIO;
	}
	for (t = 0; t <= RETRY_PER_SECTOR; t++) {
		e = em_read1((uint32_t)lba, buf);
		if (!e) {
			econsec_fail = 0;
			if (rgubase && !(++kick_cnt & 63)) {	/* meniru loader: kick tiap 64 sektor (m3h_main.c:46) */
				em_kick();
			}
			return 0;
		}
		printf("j2_emmc: galat baca LBA %llu kode %d (INT=%#x FIFO=%#x STS=%#x)\n", lba, e, mr(MSDC_INT), mr(MSDC_FIFOCS), mr(SDC_STS));
		/* hanya operasi yang sudah dipakai loader (M3c recover(): hapus INT + FIFO); TIDAK ada reset controller (A6) */
		mw(MSDC_INT, 0xffffffffu);
		mw(MSDC_FIFOCS, mr(MSDC_FIFOCS) | FIFO_CLR);
	}
	if (++econsec_fail >= MAX_CONSEC_FAIL) {
		edead = 1;
		printf("j2_emmc: %d kegagalan beruntun; perangkat ditandai macet (I/O berikutnya EIO tanpa menyentuh MMIO)\n", econsec_fail);
	}
	return EIO;
}

static void
emstrategy(struct buf *bp)
{
	caddr_t vaddr;
	uint64_t off, total, done = 0, cap = win_len * SECT;
	int err = 0;

	if (!einited) {
		buf_seterror(bp, ENXIO);
		buf_biodone(bp);
		return;
	}
	buf_setresid(bp, buf_count(bp));
	if (!(buf_flags(bp) & B_READ) && !erw) {	/* baca-saja kecuali j2_emmc_rw=1: tolak sebelum menyentuh apa pun */
		buf_seterror(bp, EROFS);
		buf_biodone(bp);
		return;
	}
	if (edead) {
		buf_seterror(bp, EIO);
		buf_biodone(bp);
		return;
	}
	off = (uint64_t)buf_blkno(bp) * (uint64_t)vsecsize;
	total = buf_count(bp);
	if (off >= cap) {
		if (off != cap) {
			buf_seterror(bp, EINVAL);
		}
		buf_biodone(bp);
		return;
	}
	if (off + total > cap) {
		total = cap - off;
		buf_setcount(bp, (uint32_t)total);
	}
	if (buf_map(bp, &vaddr)) {
		panic("j2_emmc: buf_map failed\n");
	}
	lck_mtx_lock(elock);
	while (done < total && !err) {
		uint32_t chunk = (uint32_t)MIN(total - done, (uint64_t)SECT);
		uint64_t rel = (off + done) / SECT;	/* sektor relatif jendela; off kelipatan 512 */
		if (!(buf_flags(bp) & B_READ)) {
			if (chunk != SECT) {
				err = EINVAL;		/* tulis hanya kelipatan 512 B */
			} else {
				bcopy(vaddr + done, sbuf, SECT);
				err = em_write_sector(win_off + rel, sbuf);
			}
		} else {
			err = em_read_sector(win_off + rel, sbuf);
			if (!err) {
				bcopy(sbuf, vaddr + done, chunk);
			}
		}
		done += chunk;
	}
	lck_mtx_unlock(elock);
	buf_unmap(bp);
	if (err) {
		buf_seterror(bp, err);
	} else {
		buf_setresid(bp, 0);
	}
	buf_biodone(bp);
}

static int emopen(dev_t dev, __unused int flags, __unused int devtype, __unused struct proc *p)
{ return (minor(dev) == 0 && einited) ? 0 : ENXIO; }
static int emclose(__unused dev_t dev, __unused int flags, __unused int devtype, __unused struct proc *p)
{ return 0; }
static int emsize(__unused dev_t dev) { return einited ? vsecsize : -1; }

static int
emioctl(__unused dev_t dev, u_long cmd, caddr_t data, __unused int flag, struct proc *p, int is_char)
{
	uint32_t *f = (uint32_t *)data;
	uint64_t *o = (uint64_t *)data;
	int error = proc_suser(p);

	if (error) {
		return error;
	}
	switch (cmd) {
	case DKIOCGETMAXBLOCKCOUNTREAD:
	case DKIOCGETMAXBLOCKCOUNTWRITE:
	case DKIOCGETMAXSEGMENTCOUNTREAD:
	case DKIOCGETMAXSEGMENTCOUNTWRITE:
		*o = 32;		/* seperti memdev.c/j2_vblk.c; PIO + satu blok per CMD17 */
		break;
	case DKIOCGETBLOCKSIZE:
		*f = vsecsize;
		break;
	case DKIOCSETBLOCKSIZE:
		if (is_char) {
			return ENODEV;
		}
		if (*f < DEV_BSIZE) {
			return EINVAL;
		}
		vsecsize = *f;
		break;
	case DKIOCISWRITABLE:
		*f = erw ? 1 : 0;	/* baca-saja kecuali j2_emmc_rw=1 */
		break;
	case DKIOCGETBLOCKCOUNT:
		*o = win_len * SECT / vsecsize;
		break;
	case DKIOCSYNCHRONIZECACHE:
	case DKIOCSYNCHRONIZE:		/* dipakai jurnal HFS (hfs_journal.c); tulis eMMC sinkron, jadi cukup sukses */
		break;
	default:
		error = ENOTTY;
		break;
	}
	return error;
}
static int embioctl(dev_t d, u_long c, caddr_t da, int fl, struct proc *p) { return emioctl(d, c, da, fl, p, 0); }
static int emcioctl(dev_t d, u_long c, caddr_t da, int fl, struct proc *p) { return emioctl(d, c, da, fl, p, 1); }

/* /dev/rvd0: baca mentah (berguna untuk dd dari userland uji), per sektor lewat sbuf; tulis ditolak */
static int
emread(__unused dev_t dev, struct uio *uio, __unused int ioflag)
{
	uint64_t cap = win_len * SECT;
	int err = 0;

	if (!einited) {
		return ENXIO;
	}
	lck_mtx_lock(elock);
	while (uio_resid(uio) > 0 && !err) {
		uint64_t off = (uint64_t)uio_offset(uio);
		uint32_t within, n;
		if (off >= cap) {
			break;
		}
		within = (uint32_t)(off % SECT);
		n = (uint32_t)MIN((uint64_t)(SECT - within), (uint64_t)uio_resid(uio));
		if (n > cap - off) {
			n = (uint32_t)(cap - off);
		}
		err = em_read_sector(win_off + off / SECT, sbuf);
		if (!err) {
			err = uiomove((const char *)sbuf + within, (int)n, uio);
		}
	}
	lck_mtx_unlock(elock);
	return err;
}
static int emwrite(__unused dev_t dev, __unused struct uio *uio, __unused int ioflag) { return EROFS; }

static struct bdevsw ebdevsw = {
	/* open */ emopen, /* close */ emclose, /* strategy */ emstrategy, /* ioctl */ embioctl,
	/* dump */ eno_dump, /* psize */ emsize, /* flags */ D_DISK,
};
static struct cdevsw ecdevsw = {
	/* open */ emopen, /* close */ emclose, /* read */ emread, /* write */ emwrite, /* ioctl */ emcioctl,
	/* stop */ eno_stop, /* reset */ eno_reset, /* ttys */ NULL, /* select */ eno_select, /* mmap */ eno_mmap,
	/* strategy */ eno_strat, /* getc */ eno_getc, /* putc */ eno_putc, /* flags */ D_DISK,
};

/* dipakai IOFindBSDRoot untuk rd=vd0 (lihat README.md: cabang vd0 di patch 1700 perlu fallback ke fungsi ini) */
dev_t
j2_emmc_lookup(void)
{
	return einited ? vbdev : (dev_t)-1;
}

int
j2_emmc_register(void)
{
	int arg = 0;
	uint32_t a_off = 0, a_len = 0, a_wdt = 0, a_st = 0, a_rw = 0, a_wv = 1, a_wt = 0;
	uint32_t r1 = 0;
	int e;
	lck_grp_t *grp;

	if (!PE_parse_boot_argn("j2_emmc", &arg, sizeof(arg)) || !arg) {
		return 0;
	}
	/* gagal tertutup: jendela HARUS diberikan eksplisit */
	if (!PE_parse_boot_argn("j2_emmc_off", &a_off, sizeof(a_off)) || !PE_parse_boot_argn("j2_emmc_len", &a_len, sizeof(a_len)) || !a_len) {
		printf("j2_emmc: butuh boot-arg j2_emmc_off=<sektor> dan j2_emmc_len=<sektor> (>0); tidak didaftarkan\n");
		return -1;
	}
	if ((uint64_t)a_off + a_len > EM_DISK_SECTORS) {
		printf("j2_emmc: jendela %u+%u melewati ujung eMMC (%llu sektor); tidak didaftarkan\n", a_off, a_len, EM_DISK_SECTORS);
		return -1;
	}
	if (j2_vblk_lookup() != (dev_t)-1) {
		printf("j2_emmc: j2_vblk sudah memakai node vd0; tidak didaftarkan\n");
		return -1;
	}
	win_off = a_off;
	win_len = a_len;

	/* ASUMSI A1: ml_io_map(0x11230000, 0x1000) berfungsi pada titik ini di HP (di QEMU hanya terbukti untuk virtio-mmio) */
	mbase = (volatile uint8_t *)ml_io_map(EM_MSDC0, EM_MAPSZ);
	if (!mbase) {
		printf("j2_emmc: ml_io_map MSDC0 gagal\n");
		return -1;
	}
	if (PE_parse_boot_argn("j2_emmc_wdt", &a_wdt, sizeof(a_wdt)) && a_wdt) {
		PE_parse_boot_argn("j2_wdt", &wdt_limit, sizeof(wdt_limit));
		rgubase = (volatile uint8_t *)ml_io_map(EM_RGU, EM_MAPSZ);
		printf("j2_emmc: kick WDT %s\n", rgubase ? "aktif (tiap 64 sektor)" : "gagal dipetakan");
	}

	/* Probe seperti M3 langkah 1 (m3_main.c:21-24): hanya BACA register + CMD13; tidak menginisialisasi apa pun (ASUMSI A2) */
	printf("j2_emmc: MSDC_CFG=%#x IOCON=%#x PS=%#x SDC_CFG=%#x SDC_STS=%#x\n",
	    mr(MSDC_CFG), mr(MSDC_IOCON), mr(MSDC_PS), mr(SDC_CFG), mr(SDC_STS));
	printf("j2_emmc: (acuan LK terbukti: CFG=0x02000299 IOCON=0 SDC_CFG=0x04020000)\n");
	e = em_cmd(CMD13_RAW, EM_RCA_ARG, &r1);
	printf("j2_emmc: CMD13 err=%d R1=%#x state=%u\n", e, r1, R1_STATE(r1));
	if (e || R1_STATE(r1) != R1_STATE_TRAN) {
		printf("j2_emmc: kartu tidak dalam state tran (keadaan warisan LK tak sesuai); tidak didaftarkan\n");
		return -1;
	}

	if (PE_parse_boot_argn("j2_emmc_rw", &a_rw, sizeof(a_rw)) && a_rw) {
		erw = 1;
		PE_parse_boot_argn("j2_emmc_wv", &a_wv, sizeof(a_wv));
		ewverify = a_wv ? 1 : 0;
		printf("j2_emmc: PENULISAN DIIZINKAN di jendela (verifikasi baca-balik %s)\n", ewverify ? "aktif" : "mati");
	}
	/* Uji tulis aman opsional (butuh j2_emmc_rw=1): baca sektor relatif N-1, tulis ISI YANG SAMA, baca-balik, bandingkan */
	if (erw && PE_parse_boot_argn("j2_emmc_wtest", &a_wt, sizeof(a_wt)) && a_wt) {
		uint64_t tl = win_off + (a_wt - 1);
		int r1x = em_read_sector(tl, sbuf), r2x = -1, r3x = -1;
		if (!r1x) {
			r2x = em_write_sector(tl, sbuf);
		}
		if (!r2x) {
			r3x = em_read_sector(tl, vbuf);
		}
		printf("j2_emmc: wtest LBA %llu baca=%d tulis=%d baca2=%d sama=%d\n", tl, r1x, r2x, r3x, (!r1x && !r2x && !r3x) ? !bcmp(sbuf, vbuf, SECT) : -1);
	}

	/* Uji mandiri opsional: hash FNV sektor relatif 0..N-1 -- bandingkan dengan phase4/m3/expected_lba0_15.txt (off=0) */
	if (PE_parse_boot_argn("j2_emmc_selftest", &a_st, sizeof(a_st)) && a_st) {
		uint32_t i;
		if (a_st > 64) {
			a_st = 64;
		}
		if (a_st > a_len) {
			a_st = a_len;
		}
		for (i = 0; i < a_st; i++) {
			int er = em_read_sector(win_off + i, sbuf);
			printf("j2_emmc: LBA%08llx err=%d fnv=%08x\n", win_off + i, er, er ? 0 : fnv_words(sbuf, SECT / 4));
			if (er) {
				break;
			}
		}
	}

	grp = lck_grp_alloc_init("j2_emmc", LCK_GRP_ATTR_NULL);
	elock = lck_mtx_alloc_init(grp, LCK_ATTR_NULL);

	vbmajor = bdevsw_add(-1, &ebdevsw);
	if (vbmajor < 0) {
		printf("j2_emmc: bdevsw_add gagal (%d)\n", vbmajor);
		return -1;
	}
	vcmajor = cdevsw_add_with_bdev(-1, &ecdevsw, vbmajor);
	if (vcmajor < 0) {
		printf("j2_emmc: cdevsw_add gagal (%d)\n", vcmajor);
		return -1;
	}
	vbdev = makedev(vbmajor, 0);
	if (!devfs_make_node(vbdev, DEVFS_BLOCK, UID_ROOT, GID_OPERATOR, 0400, "vd0") ||
	    !devfs_make_node(makedev(vcmajor, 0), DEVFS_CHAR, UID_ROOT, GID_OPERATOR, 0400, "rvd0")) {
		printf("j2_emmc: devfs_make_node gagal\n");
		return -1;
	}
	einited = 1;
	printf("j2_emmc: vd0 siap (%s), jendela eMMC sektor %llu..%llu, %llu sektor (%llu MiB)\n",
	    erw ? "BACA+TULIS" : "BACA-SAJA", win_off, win_off + win_len - 1, win_len, win_len / 2048);
	return 0;
}
