/*
 * j2_vblk.c - driver blok virtio-blk (virtio-mmio v2, polling) untuk xnu-4903 di QEMU "virt".
 *
 * Ditulis sendiri dari spesifikasi VIRTIO 1.x (bagian 2 "Basic Facilities", 4.2 "Virtio Over MMIO",
 * 5.2 "Block Device"). Bentuk antarmuka ke BSD meniru bsd/dev/memdev.c (APSL): bdevsw/cdevsw + node devfs
 * vd0/rvd0, tanpa IOKit/IOStorageFamily. Dipakai sebagai root lewat boot-arg rd=vd0 (lihat patch 1700).
 *
 * Aktif hanya jika boot-arg j2_vblk=1 (alamat MMIO 0x0a000000 adalah milik QEMU virt; di HP alamat itu tak dikenal).
 * Satu permintaan dalam satu waktu (mutex), bounce buffer statis 64 KiB, tanpa interupsi (polling used ring).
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
#include <pexpert/pexpert.h>
#include <miscfs/devfs/devfs.h>

extern vm_offset_t ml_io_map(vm_offset_t phys_addr, vm_size_t size);
extern uint64_t kvtophys(vm_offset_t va);

#define VIRT_MMIO_BASE   0x0a000000UL
#define VIRT_MMIO_STRIDE 0x200UL
#define VIRT_MMIO_COUNT  32

/* register MMIO (versi 2) */
#define R_MAGIC      0x000
#define R_VERSION    0x004
#define R_DEVICE_ID  0x008
#define R_DEV_FEAT   0x010
#define R_DEV_FEAT_S 0x014
#define R_DRV_FEAT   0x020
#define R_DRV_FEAT_S 0x024
#define R_Q_SEL      0x030
#define R_Q_NUM_MAX  0x034
#define R_Q_NUM      0x038
#define R_Q_READY    0x044
#define R_Q_NOTIFY   0x050
#define R_STATUS     0x070
#define R_Q_DESC_LO  0x080
#define R_Q_DESC_HI  0x084
#define R_Q_DRV_LO   0x090
#define R_Q_DRV_HI   0x094
#define R_Q_DEV_LO   0x0a0
#define R_Q_DEV_HI   0x0a4
#define R_CONFIG     0x100

#define ST_ACK 1
#define ST_DRIVER 2
#define ST_DRIVER_OK 4
#define ST_FEATURES_OK 8
#define ST_FAILED 0x80

#define VIRTIO_F_VERSION_1_BIT 0   /* bit 32 => bit 0 pada word 1 */
#define VIRTIO_BLK_T_IN  0
#define VIRTIO_BLK_T_OUT 1

#define QN 8                        /* panjang antrean */
#define BOUNCE_SZ 65536
#define SECT 512

struct vdesc { uint64_t addr; uint32_t len; uint16_t flags; uint16_t next; };
struct vavail { uint16_t flags; uint16_t idx; uint16_t ring[QN]; uint16_t used_event; };
struct vused_el { uint32_t id; uint32_t len; };
struct vused { uint16_t flags; uint16_t idx; struct vused_el ring[QN]; uint16_t avail_event; };
struct vreq_hdr { uint32_t type; uint32_t reserved; uint64_t sector; };

static struct vdesc  q_desc[QN]   __attribute__((aligned(4096)));
static struct vavail q_avail      __attribute__((aligned(4096)));
static struct vused  q_used       __attribute__((aligned(4096)));
static struct vreq_hdr q_hdr      __attribute__((aligned(64)));
static volatile uint8_t q_status  __attribute__((aligned(64)));
static uint8_t bounce[BOUNCE_SZ]  __attribute__((aligned(4096)));

static volatile uint8_t *vbase;     /* basis MMIO transport terpilih */
static uint64_t vcap_sectors;       /* kapasitas dalam sektor 512 B */
static uint16_t last_used;
static int vsecsize = DEV_BSIZE;    /* ukuran blok logis (bisa diubah HFS lewat DKIOCSETBLOCKSIZE) */
static int vinited;
static int vbmajor = -1, vcmajor = -1;
static dev_t vbdev = -1;
static lck_mtx_t *vlock;

static inline uint32_t rd32(uint32_t off) { return *(volatile uint32_t *)(vbase + off); }
static inline void wr32(uint32_t off, uint32_t v) { *(volatile uint32_t *)(vbase + off) = v; }
static inline void dmb(void) { __asm__ volatile("dmb sy" ::: "memory"); }

/* satu permintaan sinkron: sector (512 B) dan len (kelipatan 512) memakai bounce[] */
static int
vblk_xfer(int write, uint64_t sector, uint32_t len)
{
	uint64_t pa_hdr = kvtophys((vm_offset_t)&q_hdr);
	uint64_t pa_buf = kvtophys((vm_offset_t)bounce);
	uint64_t pa_st = kvtophys((vm_offset_t)&q_status);
	uint16_t idx;
	int spins;

	q_hdr.type = write ? VIRTIO_BLK_T_OUT : VIRTIO_BLK_T_IN;
	q_hdr.reserved = 0;
	q_hdr.sector = sector;
	q_status = 0xff;

	q_desc[0].addr = pa_hdr; q_desc[0].len = sizeof(q_hdr); q_desc[0].flags = 1 /* NEXT */; q_desc[0].next = 1;
	q_desc[1].addr = pa_buf; q_desc[1].len = len;
	q_desc[1].flags = (write ? 0 : 2 /* WRITE */) | 1; q_desc[1].next = 2;
	q_desc[2].addr = pa_st; q_desc[2].len = 1; q_desc[2].flags = 2; q_desc[2].next = 0;

	idx = q_avail.idx;
	q_avail.ring[idx % QN] = 0;
	dmb();
	q_avail.idx = idx + 1;
	dmb();
	wr32(R_Q_NOTIFY, 0);

	for (spins = 0; spins < 3000000; spins++) {       /* ~ 3 dtk (delay 1 us) */
		dmb();
		if (q_used.idx != last_used) {
			break;
		}
		delay(1);
	}
	if (q_used.idx == last_used) {
		printf("j2_vblk: timeout sector %llu len %u\n", sector, len);
		return EIO;
	}
	last_used = q_used.idx;
	dmb();
	return q_status == 0 ? 0 : EIO;
}

static void
vblkstrategy(struct buf *bp)
{
	caddr_t vaddr;
	uint64_t off, total, done = 0;
	int err = 0, is_read = (buf_flags(bp) & B_READ) != 0;

	if (!vinited) {
		buf_seterror(bp, ENXIO);
		buf_biodone(bp);
		return;
	}
	buf_setresid(bp, buf_count(bp));
	off = (uint64_t)buf_blkno(bp) * (uint64_t)vsecsize;
	total = buf_count(bp);
	if (off >= vcap_sectors * SECT) {
		if (off != vcap_sectors * SECT) {
			buf_seterror(bp, EINVAL);
		}
		buf_biodone(bp);
		return;
	}
	if (off + total > vcap_sectors * SECT) {
		total = vcap_sectors * SECT - off;
		buf_setcount(bp, (uint32_t)total);
	}
	if (buf_map(bp, &vaddr)) {
		panic("j2_vblk: buf_map failed\n");
	}
	lck_mtx_lock(vlock);
	while (done < total && !err) {
		uint32_t chunk = (uint32_t)MIN(total - done, (uint64_t)BOUNCE_SZ);
		uint32_t padded = (chunk + SECT - 1) & ~(uint32_t)(SECT - 1);
		uint64_t sec = (off + done) / SECT;
		if (is_read) {
			err = vblk_xfer(0, sec, padded);
			if (!err) {
				bcopy(bounce, vaddr + done, chunk);
			}
		} else {
			bcopy(vaddr + done, bounce, chunk);
			if (padded > chunk) {
				bzero(bounce + chunk, padded - chunk);
			}
			err = vblk_xfer(1, sec, padded);
		}
		done += chunk;
	}
	lck_mtx_unlock(vlock);
	buf_unmap(bp);
	if (err) {
		buf_seterror(bp, err);
	} else {
		buf_setresid(bp, 0);
	}
	buf_biodone(bp);
}

static int vblkopen(dev_t dev, __unused int flags, __unused int devtype, __unused struct proc *p)
{ return (minor(dev) == 0 && vinited) ? 0 : ENXIO; }
static int vblkclose(__unused dev_t dev, __unused int flags, __unused int devtype, __unused struct proc *p)
{ return 0; }
static int vblksize(__unused dev_t dev) { return vinited ? vsecsize : -1; }

static int
vblkioctl(__unused dev_t dev, u_long cmd, caddr_t data, __unused int flag, struct proc *p, int is_char)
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
		*o = 32;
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
		*f = 1;
		break;
	case DKIOCGETBLOCKCOUNT:
		*o = vcap_sectors * SECT / vsecsize;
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
static int vblkbioctl(dev_t d, u_long c, caddr_t da, int fl, struct proc *p) { return vblkioctl(d, c, da, fl, p, 0); }
static int vblkcioctl(dev_t d, u_long c, caddr_t da, int fl, struct proc *p) { return vblkioctl(d, c, da, fl, p, 1); }

static int
vblkrw(__unused dev_t dev, struct uio *uio, __unused int ioflag)
{
	/* akses mentah (read/write /dev/rvd0) belum didukung; root HFS lewat bdevsw saja */
	(void)uio;
	return ENODEV;
}

static struct bdevsw vbdevsw = {
	/* open */ vblkopen, /* close */ vblkclose, /* strategy */ vblkstrategy, /* ioctl */ vblkbioctl,
	/* dump */ eno_dump, /* psize */ vblksize, /* flags */ D_DISK,
};
static struct cdevsw vcdevsw = {
	/* open */ vblkopen, /* close */ vblkclose, /* read */ vblkrw, /* write */ vblkrw, /* ioctl */ vblkcioctl,
	/* stop */ eno_stop, /* reset */ eno_reset, /* ttys */ NULL, /* select */ eno_select, /* mmap */ eno_mmap,
	/* strategy */ eno_strat, /* getc */ eno_getc, /* putc */ eno_putc, /* flags */ D_DISK,
};

/* dipakai IOFindBSDRoot untuk rd=vd0 */
dev_t
j2_vblk_lookup(void)
{
	return vinited ? vbdev : (dev_t)-1;
}

static int
vblk_init_transport(volatile uint8_t *b)
{
	uint64_t pa;
	uint32_t st, qmax, fh;

	vbase = b;
	wr32(R_STATUS, 0);
	wr32(R_STATUS, ST_ACK);
	wr32(R_STATUS, ST_ACK | ST_DRIVER);
	wr32(R_DEV_FEAT_S, 1);
	fh = rd32(R_DEV_FEAT);
	if (!(fh & (1u << VIRTIO_F_VERSION_1_BIT))) {
		printf("j2_vblk: perangkat tanpa VIRTIO_F_VERSION_1 (butuh virtio-mmio.force-legacy=false)\n");
		return -1;
	}
	wr32(R_DRV_FEAT_S, 0); wr32(R_DRV_FEAT, 0);
	wr32(R_DRV_FEAT_S, 1); wr32(R_DRV_FEAT, 1u << VIRTIO_F_VERSION_1_BIT);
	wr32(R_STATUS, ST_ACK | ST_DRIVER | ST_FEATURES_OK);
	st = rd32(R_STATUS);
	if (!(st & ST_FEATURES_OK)) {
		printf("j2_vblk: FEATURES_OK ditolak (status %#x)\n", st);
		return -1;
	}
	wr32(R_Q_SEL, 0);
	qmax = rd32(R_Q_NUM_MAX);
	if (qmax < QN || rd32(R_Q_READY)) {
		printf("j2_vblk: antrean 0 tak cocok (max %u)\n", qmax);
		return -1;
	}
	wr32(R_Q_NUM, QN);
	pa = kvtophys((vm_offset_t)q_desc);  wr32(R_Q_DESC_LO, (uint32_t)pa); wr32(R_Q_DESC_HI, (uint32_t)(pa >> 32));
	pa = kvtophys((vm_offset_t)&q_avail); wr32(R_Q_DRV_LO, (uint32_t)pa);  wr32(R_Q_DRV_HI, (uint32_t)(pa >> 32));
	pa = kvtophys((vm_offset_t)&q_used);  wr32(R_Q_DEV_LO, (uint32_t)pa);  wr32(R_Q_DEV_HI, (uint32_t)(pa >> 32));
	dmb();
	wr32(R_Q_READY, 1);
	wr32(R_STATUS, ST_ACK | ST_DRIVER | ST_FEATURES_OK | ST_DRIVER_OK);
	vcap_sectors = (uint64_t)rd32(R_CONFIG) | ((uint64_t)rd32(R_CONFIG + 4) << 32);
	return 0;
}

int
j2_vblk_register(void)
{
	int arg = 0, i;
	volatile uint8_t *map;
	lck_grp_t *grp;

	if (!PE_parse_boot_argn("j2_vblk", &arg, sizeof(arg)) || !arg) {
		return 0;
	}
	map = (volatile uint8_t *)ml_io_map(VIRT_MMIO_BASE, VIRT_MMIO_STRIDE * VIRT_MMIO_COUNT);
	if (!map) {
		printf("j2_vblk: ml_io_map gagal\n");
		return -1;
	}
	for (i = 0; i < VIRT_MMIO_COUNT; i++) {
		volatile uint8_t *b = map + i * VIRT_MMIO_STRIDE;
		if (*(volatile uint32_t *)(b + R_MAGIC) != 0x74726976 || *(volatile uint32_t *)(b + R_DEVICE_ID) != 2) {
			continue;
		}
		if (*(volatile uint32_t *)(b + R_VERSION) != 2) {
			printf("j2_vblk: transport %d versi %u (butuh 2: -global virtio-mmio.force-legacy=false)\n", i,
			    *(volatile uint32_t *)(b + R_VERSION));
			continue;
		}
		if (vblk_init_transport(b)) {
			wr32(R_STATUS, ST_FAILED);
			continue;
		}
		break;
	}
	if (i == VIRT_MMIO_COUNT) {
		printf("j2_vblk: tidak ada perangkat virtio-blk\n");
		return -1;
	}
	grp = lck_grp_alloc_init("j2_vblk", LCK_GRP_ATTR_NULL);
	vlock = lck_mtx_alloc_init(grp, LCK_ATTR_NULL);

	vbmajor = bdevsw_add(-1, &vbdevsw);
	if (vbmajor < 0) {
		printf("j2_vblk: bdevsw_add gagal (%d)\n", vbmajor);
		return -1;
	}
	vcmajor = cdevsw_add_with_bdev(-1, &vcdevsw, vbmajor);
	if (vcmajor < 0) {
		printf("j2_vblk: cdevsw_add gagal (%d)\n", vcmajor);
		return -1;
	}
	vbdev = makedev(vbmajor, 0);
	if (!devfs_make_node(vbdev, DEVFS_BLOCK, UID_ROOT, GID_OPERATOR, 0600, "vd0") ||
	    !devfs_make_node(makedev(vcmajor, 0), DEVFS_CHAR, UID_ROOT, GID_OPERATOR, 0600, "rvd0")) {
		printf("j2_vblk: devfs_make_node gagal\n");
		return -1;
	}
	vinited = 1;
	printf("j2_vblk: vd0 siap, transport %d, %llu sektor (%llu MiB)\n", i, vcap_sectors, vcap_sectors / 2048);
	return 0;
}
