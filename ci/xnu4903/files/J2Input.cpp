/*
 * ios-j2prime patch 4700: driver tombol + sentuh SM-G532G (MT6737T), semuanya polling.
 *  Tombol  : Volume Up = GPIO85, Home = GPIO86 (pull-up, aktif rendah);
 *            Power / Volume Down = PMIC MT6328 TOPSTATUS (0x220) bit 1 / bit 2 (0 = ditekan) lewat PWRAP WACS2.
 *  Sentuh  : Zinitix BT541 @0x20 di I2C3 (0x1100f000, SDA/SCL = GPIO53/54 fungsi 1), catu VGP1 3,0 V,
 *            INT GPIO62 (aktif rendah, dibaca lewat polling). Semua lewat FIFO 8 byte: status 4 byte, lalu tiap jari 8 byte dari alamatnya sendiri.
 * Nilai pin, register PMIC dan kanal DMA dibaca dari kernel Android perangkat ini (TWRP).
 * Aktif hanya dgn boot-arg j2_input=1.
 */
#include <pexpert/arm64/board_config.h>
#if defined(ARM64_BOARD_CONFIG_MT6737T)
#include <IOKit/IOService.h>
#include <IOKit/IOLib.h>
#include <IOKit/IOBufferMemoryDescriptor.h>
#include <pexpert/pexpert.h>
#include <kern/thread.h>

extern "C" vm_offset_t ml_io_map(vm_offset_t phys_addr, vm_size_t size);
extern "C" void j2_hid_key(int key, int down);
extern "C" volatile uint32_t j2_swap_count;    /* J2Display.cpp */
extern "C" volatile uint32_t j2_sb_ready;     /* J2Display.cpp: SpringBoard sudah membuka layar */
extern "C" volatile uint32_t j2_halt_now;      /* bsd_init.c (patch 3300/3700) */
extern "C" void j2_hid_touch(int finger, int down, int x, int y);

#define PA_PERICFG  0x10002000UL
#define PA_PWRAP    0x10001000UL
#define PA_GPIO     0x10211000UL
#define PA_I2C3     0x1100f000UL
#define PA_APDMA    0x11000000UL
#define DMA_I2C3    0x300

#define REG32(base, off) (*(volatile uint32_t *)((base) + (off)))
#define REG16(base, off) (*(volatile uint16_t *)((base) + (off)))

static volatile uint8_t *gPeri, *gPwrap, *gGpio, *gI2c, *gDma;
static uint8_t *gDmaBuf;
static uint32_t gDmaPhys;

/* ---------------- PMIC lewat PWRAP (sudah diinisialisasi bootloader) ---------------- */

#define WACS2_CMD     0xa0
#define WACS2_RDATA   0xa4
#define WACS2_VLDCLR  0xa8
#define WACS_FSM(v)   (((v) >> 16) & 7)

#define PMIC_TOPSTATUS      0x0220
#define PMIC_VGP1_CON0      0x0a2c
#define PMIC_DLDO_ANA_CON4  0x0a72

static bool
pwrap_wait(uint32_t state)
{
	for (int i = 0; i < 1000; i++) {
		uint32_t fsm = WACS_FSM(REG32(gPwrap, WACS2_RDATA));
		if (fsm == state) {
			return true;
		}
		if (state == 0 && fsm == 6) {
			REG32(gPwrap, WACS2_VLDCLR) = 1;
		}
		IODelay(2);
	}
	return false;
}

static bool
pmic_read(uint32_t reg, uint16_t *val)
{
	if (!pwrap_wait(0)) {
		return false;
	}
	REG32(gPwrap, WACS2_CMD) = (reg >> 1) << 16;
	if (!pwrap_wait(6)) {
		return false;
	}
	*val = (uint16_t)REG32(gPwrap, WACS2_RDATA);
	REG32(gPwrap, WACS2_VLDCLR) = 1;
	return true;
}

static bool
pmic_write(uint32_t reg, uint16_t val)
{
	if (!pwrap_wait(0)) {
		return false;
	}
	REG32(gPwrap, WACS2_CMD) = (1u << 31) | ((reg >> 1) << 16) | val;
	return pwrap_wait(0);
}

/* ---------------- GPIO ---------------- */

static int
gpio_din(int pin)
{
	return (REG32(gGpio, 0x200 + (pin / 32) * 0x10) >> (pin % 32)) & 1;
}

static int
gpio_mode(int pin)
{
	return (REG32(gGpio, 0x300 + (pin / 10) * 0x10) >> ((pin % 10 >= 5 ? 16 : 0) + (pin % 5) * 3)) & 7;
}

static void
gpio_set_mode(int pin, int mode)
{
	uint32_t off = 0x300 + (pin / 10) * 0x10;
	int shift = (pin % 10 >= 5 ? 16 : 0) + (pin % 5) * 3;
	REG32(gGpio, off) = (REG32(gGpio, off) & ~(7u << shift)) | ((uint32_t)mode << shift);
}

/* ---------------- I2C3 (tulis FIFO, baca DMA) ---------------- */

#define I2C_DATA_PORT      0x00
#define I2C_SLAVE_ADDR     0x04
#define I2C_INTR_MASK      0x08
#define I2C_INTR_STAT      0x0c
#define I2C_CONTROL        0x10
#define I2C_TRANSFER_LEN   0x14
#define I2C_TRANSAC_LEN    0x18
#define I2C_TIMING         0x20
#define I2C_START          0x24
#define I2C_FIFO_ADDR_CLR  0x38
#define I2C_IO_CONFIG      0x40
#define I2C_HS             0x48
#define I2C_SOFTRESET      0x50

#define BT541_ADDR  0x20

static int gI2cErrLog;

static void
i2c_init(void)
{
	REG32(gPeri, 0x10) = (1u << 26) | (1u << 12);  /* PDN0_CLR: clock I2C3 + AP_DMA */
	IODelay(20);
	REG16(gI2c, I2C_SOFTRESET) = 1;
	IODelay(20);
	REG32(gDma, DMA_I2C3 + 0x0c) = 2;               /* AP_DMA RST: hard, lalu lepas (i2c-mt65xx.c) */
	IODelay(50);
	REG32(gDma, DMA_I2C3 + 0x0c) = 0;
	REG16(gI2c, I2C_IO_CONFIG) = 0x3;               /* open drain */
	REG16(gI2c, I2C_HS) = 0;
	REG16(gI2c, I2C_TIMING) = 19;                   /* sumber 13,6 MHz (DT clock-frequency) / 2 / 20 = 340 kHz */
	REG16(gI2c, I2C_CONTROL) = (1 << 3) | (1 << 5); /* clock stretch + deteksi NACK */
	REG16(gI2c, I2C_INTR_MASK) = 0;
}

static bool
i2c_xfer(uint8_t *buf, int len, bool read)
{
	uint16_t control = (1 << 3) | (1 << 5);
	bool dma = read && len > 8;                    /* FIFO 8 byte */
	if (dma) {
		control |= 1 << 2;                     /* DMA_EN */
		REG32(gDma, DMA_I2C3 + 0x00) = 0;      /* INT_FLAG */
		REG32(gDma, DMA_I2C3 + 0x18) = 1;      /* CON: RX */
		REG32(gDma, DMA_I2C3 + 0x20) = gDmaPhys;
		REG32(gDma, DMA_I2C3 + 0x28) = (uint32_t)len;
		__asm__ volatile ("dsb sy");
		REG32(gDma, DMA_I2C3 + 0x08) = 1;      /* EN */
	}
	REG16(gI2c, I2C_CONTROL) = control;
	REG16(gI2c, I2C_SLAVE_ADDR) = (BT541_ADDR << 1) | (read ? 1 : 0);
	REG16(gI2c, I2C_INTR_STAT) = 0x1f;
	REG16(gI2c, I2C_FIFO_ADDR_CLR) = 1;
	REG16(gI2c, I2C_TRANSFER_LEN) = (uint16_t)len;
	REG16(gI2c, I2C_TRANSAC_LEN) = 1;
	if (!read) {
		for (int i = 0; i < len; i++) {
			REG16(gI2c, I2C_DATA_PORT) = buf[i];
		}
	}
	REG16(gI2c, I2C_START) = 1;
	uint16_t st = 0;
	for (int i = 0; i < 2000; i++) {
		st = REG16(gI2c, I2C_INTR_STAT);
		if ((st & 0x6) || ((st & 0x1) && (!dma || !(REG32(gDma, DMA_I2C3 + 0x08) & 1)))) {
			break;
		}
		IODelay(5);
	}
	if ((st & 0x7) != 0x1 || (dma && (REG32(gDma, DMA_I2C3 + 0x08) & 1))) {
		if (gI2cErrLog < 12) {
			gI2cErrLog++;
			printf("j2input: i2c %s len %d gagal, intr 0x%x\n", read ? "baca" : "tulis", len, st);
		}
		if (dma) {
			REG32(gDma, DMA_I2C3 + 0x0c) = 1;  /* RST (warm) */
		}
		i2c_init();
		return false;
	}
	if (read) {
		__asm__ volatile ("dsb sy");
		for (int i = 0; i < len; i++) {
			buf[i] = dma ? ((volatile uint8_t *)gDmaBuf)[i] : (uint8_t)REG16(gI2c, I2C_DATA_PORT);
		}
	}
	return true;
}

/* ---------------- Zinitix BT541 ---------------- */

static bool
zt_cmd(uint16_t cmd)
{
	uint8_t b[2] = { (uint8_t)cmd, (uint8_t)(cmd >> 8) };
	return i2c_xfer(b, 2, false);
}

static bool
zt_write(uint16_t reg, uint16_t val)
{
	uint8_t b[4] = { (uint8_t)reg, (uint8_t)(reg >> 8), (uint8_t)val, (uint8_t)(val >> 8) };
	return i2c_xfer(b, 4, false);
}

static bool
zt_read(uint16_t reg, uint8_t *buf, int len)
{
	if (!zt_cmd(reg)) {
		return false;
	}
	IODelay(10);
	return i2c_xfer(buf, len, true);
}

static bool
zt_power_and_init(void)
{
	uint16_t con0 = 0, sel = 0;
	bool a = pmic_read(PMIC_VGP1_CON0, &con0);
	bool b = pmic_read(PMIC_DLDO_ANA_CON4, &sel);
	printf("j2input: VGP1 sebelum: CON0=0x%x(%d) ANA_CON4=0x%x(%d)\n", con0, a, sel, b);
	if (!a || !b) {
		return false;
	}
	pmic_write(PMIC_DLDO_ANA_CON4, (uint16_t)((sel & ~0x70) | (6 << 4)));  /* 3,0 V */
	pmic_write(PMIC_VGP1_CON0, (uint16_t)(con0 | 0x2));
	pmic_read(PMIC_VGP1_CON0, &con0);
	pmic_read(PMIC_DLDO_ANA_CON4, &sel);
	printf("j2input: VGP1 sesudah: CON0=0x%x ANA_CON4=0x%x\n", con0, sel);
	IOSleep(50);

	printf("j2input: mode pin I2C3 53=%d 54=%d; INT(62)=%d\n", gpio_mode(53), gpio_mode(54), gpio_din(62));
	gpio_set_mode(53, 1);
	gpio_set_mode(54, 1);
	i2c_init();

	/* urutan nyala firmware (driver mainline zinitix.c; kode chip di 0xcc00 seperti driver Samsung) */
	uint8_t id[2] = { 0 };
	if (!zt_write(0xc000, 1)) {
		return false;
	}
	IODelay(10);
	zt_read(0xcc00, id, 2);
	printf("j2input: kode chip 0x%02x%02x (harapan 0xe240)\n", id[1], id[0]);
	if (id[1] != 0xe2 || id[0] != 0x40) {
		return false;
	}
	zt_cmd(0xc004);
	IODelay(10);
	zt_write(0xc002, 1);
	IOSleep(2);
	zt_write(0xc001, 1);
	IOSleep(150);

	zt_cmd(0x0000);                    /* soft reset */
	IOSleep(10);
	uint8_t rev[2] = { 0 }, fw[2] = { 0 }, dat[2] = { 0 };
	zt_read(0x0011, rev, 2);
	zt_read(0x0012, fw, 2);
	zt_read(0x0013, dat, 2);
	printf("j2input: BT541 rev 0x%02x%02x fw 0x%02x%02x data 0x%02x%02x (Android: fw 4, data 0x13)\n",
	    rev[1], rev[0], fw[1], fw[0], dat[1], dat[0]);
	zt_write(0x00f0, 0);
	zt_write(0x00c0, 539);
	zt_write(0x00c1, 959);
	zt_write(0x0015, 5);
	zt_write(0x00b0, 0);
	zt_write(0x0019, 2);
	zt_write(0x0010, 2);
	uint32_t opt = 0;
	PE_parse_boot_argn("j2_tsp_opt", &opt, sizeof(opt));   /* 0x0116 bit 0 = mode charger; driver Android HP ini selalu 0 */
	zt_write(0x0116, (uint16_t)opt);
	bool ok = zt_write(0x00f0, 0x003f);         /* jumlah, turun, geser, naik, telapak, tolak telapak (seperti Android) */
	for (int i = 0; i < 10; i++) {
		zt_cmd(0x0003);
		IODelay(10);
	}
	return ok;
}

#define ZT_FINGERS 5

static struct { bool down; uint8_t cand; int x, y, cx, cy; } gFinger[ZT_FINGERS];

/* 64 kejadian jari terakhir; dicetak saat uji diakhiri (log 40 baris pertama selalu tertimpa di ring) */
static struct { uint32_t ms; int16_t x, y; uint8_t i, now, cnt, sub, irq, w; uint16_t st; } gTLog[64];
static uint32_t gTLogN, gTBadRange, gTBadOnce, gTBadStat, gTPalm, gTEmpty;

static void
zt_dump(void)
{
	printf("j2input: sentuh: %u kejadian, ditolak: %u di luar layar, %u terlalu singkat, %u status rusak, %u telapak; %u INT kosong\n",
	    gTLogN, gTBadRange, gTBadOnce, gTBadStat, gTPalm, gTEmpty);
	for (uint32_t k = gTLogN > 64 ? gTLogN - 64 : 0; k < gTLogN; k++) {
		auto &e = gTLog[k % 64];
		printf("j2input: %u ms jari %u %s x %d y %d st %04x jml %u sub %02x lebar %u int %u\n", e.ms, e.i, e.now ? "turun" : "naik",
		    e.x, e.y, e.st, e.cnt, e.sub, e.w, e.irq);
	}
}

/* Tiap 8 ms. Mengikuti driver Android (bt541_ts.c): register dibaca hanya bila INT rendah; status 0 = interupsi berkala tanpa data, status 1 /
 * 0xffff / bit 13 = data rusak; byte ke-3 = JUMLAH jari (dulu keliru dianggap bitmask); jari ada bila bit EXIST di sub_status menyala.
 * Tanpa INT, register hanya dibaca ulang untuk memastikan jari baru, dan tiap 64 ms selama ada jari (kalau-kalau INT "naik" terlewat). */
static void
zt_poll(void)
{
	static uint32_t n;
	uint8_t hd[4] = { 0 }, pt[ZT_FINGERS][8] = { { 0 } };
	bool irq = !gpio_din(62), down = false, cand = false;

	n++;
	for (int i = 0; i < ZT_FINGERS; i++) {
		down |= gFinger[i].down;
		cand |= gFinger[i].cand != 0;
	}
	if (!irq && !cand && !(down && n % 8 == 0)) {
		return;
	}
	if (!zt_read(0x0080, hd, 4)) {
		return;
	}
	uint16_t st = (uint16_t)(hd[0] | (hd[1] << 8));
	int cnt = hd[2], found = 0;
	if (st == 0xffff || (st & (1u << 13)) || cnt > ZT_FINGERS) {
		gTBadStat++;                        /* tanpa ack: INT tetap rendah, dicoba lagi 8 ms kemudian */
		if (gTBadStat % 64 == 0) {
			zt_cmd(0x0003);
		}
		return;
	}
	if (irq && st <= 1) {
		gTEmpty++;
		zt_cmd(0x0003);
		return;
	}
	if (st & (1u << 5)) {                       /* telapak / gangguan: chip sendiri menolak bingkai ini */
		gTPalm++;
		cnt = 0;
	}
	for (int i = 0; i < ZT_FINGERS && found < cnt; i++) {
		if (!zt_read((uint16_t)(0x0082 + 4 * i), pt[i], 8)) {
			return;
		}
		found += pt[i][5] & 1;
	}
	for (int i = 0; i < ZT_FINGERS; i++) {
		bool now = (pt[i][5] & 1) != 0;
		int x = pt[i][0] | (pt[i][1] << 8), y = pt[i][2] | (pt[i][3] << 8);
		if (now && (x >= 540 || y >= 960)) {
			gTBadRange++;
			now = false;
		}
		/* sentuhan hantu (uji #37, #40): jari baru harus bertahan 3 bacaan (16 ms) di tempat yang berdekatan */
		if (now && !gFinger[i].down) {
			int dx = x - gFinger[i].cx, dy = y - gFinger[i].cy;
			bool near = gFinger[i].cand && dx * dx + dy * dy < 80 * 80;
			gFinger[i].cand = (uint8_t)(near ? gFinger[i].cand + 1 : 1);
			gFinger[i].cx = x;
			gFinger[i].cy = y;
			if (gFinger[i].cand < 3) {
				continue;
			}
		} else if (!now && gFinger[i].cand) {
			gTBadOnce++;
		}
		gFinger[i].cand = 0;
		if (now) {
			gFinger[i].x = x;
			gFinger[i].y = y;
		}
		if (now != gFinger[i].down) {
			uint64_t ns = 0;
			absolutetime_to_nanoseconds(mach_absolute_time(), &ns);
			auto &e = gTLog[gTLogN++ % 64];
			e.ms = (uint32_t)(ns / 1000000);
			e.x = (int16_t)gFinger[i].x;
			e.y = (int16_t)gFinger[i].y;
			e.i = (uint8_t)i;
			e.now = now;
			e.cnt = hd[2];
			e.st = st;
			e.w = pt[i][4];
			e.sub = pt[i][5];
			e.irq = irq;
		}
		if (now || gFinger[i].down) {
			j2_hid_touch(i, now, gFinger[i].x, gFinger[i].y);
		}
		gFinger[i].down = now;
	}
	zt_cmd(0x0003);                             /* ack */
}

/* ---------------- thread polling ---------------- */

static void
j2input_thread(void *arg __unused, wait_result_t wr __unused)
{
	bool prev[4] = { false, false, false, false };
	bool touch_ok = false;
	int touch_tries = 0, combo = 0, wakes = 0;
	uint32_t last_swap = 0, still = 0;
	bool used = false, dumped = false;

	printf("j2input: mulai; GPIO85=%d GPIO86=%d mode %d/%d\n", gpio_din(85), gpio_din(86), gpio_mode(85), gpio_mode(86));
	gpio_set_mode(85, 0);              /* Volume Up: percobaan, seperti Android. Home (86) dibiarkan di mode 1: terbukti terbaca di uji #22 */
	for (uint32_t tick = 0;; tick++) {
		IOSleep(8);
		if (touch_ok) {
			zt_poll();
		}
		IOSleep(8);

		/* indeks: 0 power, 1 vol+, 2 vol-, 3 home */
		bool cur[4] = { prev[0], !gpio_din(85), prev[2], !gpio_din(86) };
		uint16_t top;
		if (pmic_read(PMIC_TOPSTATUS, &top)) {
			cur[0] = !(top & 0x2);
			cur[2] = !(top & 0x4);
		}
		for (int i = 0; i < 4; i++) {
			if (cur[i] != prev[i]) {
				used = true;
				printf("j2input: tombol %d %s\n", i, cur[i] ? "ditekan" : "dilepas");
				j2_hid_key(i, cur[i]);
				prev[i] = cur[i];
			}
		}

		/* Home + Volume Down ditahan ~4 dtk: akhiri uji (unmount bersih lalu reset ke TWRP) */
		combo = (cur[2] && cur[3]) ? combo + 1 : 0;
		if (combo == 200 && !j2_halt_now) {
			printf("j2input: Home + Volume Down -> akhiri uji\n");
			j2_halt_now = 1;
		}
		if (j2_halt_now && !dumped) {              /* tombol, suhu, atau baterai */
			dumped = true;
			zt_dump();
		}

		/*
		 * Uji #26: SpringBoard siap pada t~180 dtk dgn layar "tidur"; bingkai logo Apple tertinggal sampai tombol ditekan.
		 * Uji #29: boot pertama baru siap pada t>809 dtk; hitungan sejak t=150 dtk habis duluan. Maka mulai sejak SpringBoard membuka layar:
		 * bila gambar tak berubah 25 dtk dan belum ada tombol yg dipakai, tekan Home (maks 8x) sampai layar berubah.
		 */
		if (j2_swap_count != last_swap) {
			if (wakes > 0 && !used) {
				printf("j2input: layar bangun sesudah %d tekan Home otomatis\n", wakes);
				used = true;
			}
			last_swap = j2_swap_count;
			still = 0;
		} else {
			still++;
		}
		if (!used && wakes < 8 && last_swap > 0 && still >= 1250) {
			uint64_t ns = 0;
			absolutetime_to_nanoseconds(mach_absolute_time(), &ns);
			if (j2_sb_ready != 0) {
				wakes++;
				still = 0;
				printf("j2input: Home otomatis ke-%d (t=%llu dtk)\n", wakes, ns / 1000000000ULL);
				j2_hid_key(3, 1);
				IOSleep(80);
				j2_hid_key(3, 0);
			}
		}

		if (touch_ok) {
			zt_poll();
		} else if (touch_tries < 3 && tick == 300u + (uint32_t)touch_tries * 600u) {
			touch_tries++;
			touch_ok = zt_power_and_init();
			printf("j2input: sentuh %s (percobaan %d)\n", touch_ok ? "siap" : "GAGAL", touch_tries);
		}
	}
}

class J2Input : public IOService {
	OSDeclareDefaultStructors(J2Input);
public:
	virtual bool start(IOService *provider) override;
};
OSDefineMetaClassAndStructors(J2Input, IOService);

bool
J2Input::start(IOService *provider)
{
	uint32_t v = 0;
	if (!PE_parse_boot_argn("j2_input", &v, sizeof(v)) || !v || !IOService::start(provider)) {
		return false;
	}
	gPeri = (volatile uint8_t *)ml_io_map(PA_PERICFG, 0x1000);
	gPwrap = (volatile uint8_t *)ml_io_map(PA_PWRAP, 0x1000);
	gGpio = (volatile uint8_t *)ml_io_map(PA_GPIO, 0x1000);
	gI2c = (volatile uint8_t *)ml_io_map(PA_I2C3, 0x1000);
	gDma = (volatile uint8_t *)ml_io_map(PA_APDMA, 0x1000);
	IOBufferMemoryDescriptor *md = IOBufferMemoryDescriptor::inTaskWithPhysicalMask(kernel_task,
	    kIODirectionInOut | kIOMapInhibitCache, 64, 0xfffff000ULL);
	if (md) {
		md->prepare();
		gDmaBuf = (uint8_t *)md->getBytesNoCopy();
		gDmaPhys = (uint32_t)md->getPhysicalSegment(0, NULL, kIOMemoryMapperNone);
	}
	if (!gPeri || !gPwrap || !gGpio || !gI2c || !gDma || !gDmaBuf || !gDmaPhys) {
		printf("j2input: ml_io_map gagal\n");
		return false;
	}
	thread_t thread;
	if (kernel_thread_start(j2input_thread, NULL, &thread) != KERN_SUCCESS) {
		return false;
	}
	thread_deallocate(thread);
	return true;
}
#endif /* ARM64_BOARD_CONFIG_MT6737T */
