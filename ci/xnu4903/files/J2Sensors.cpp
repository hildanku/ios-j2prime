/*
 * ios-j2prime patch 5400: suhu CPU, baterai asli dan pengaman uji.
 *  Suhu    : TS_MCU1..3 lewat AUXADC kanal 11 (0x11001000), pemilih sensor TS_CON1 (0x10209604). Rumus mtk_ts_cpu.c (MT6735);
 *            kalibrasi eFuse dibaca dari /proc/driver/thermal/tzcpu_read_temperature di TWRP perangkat ini.
 *  Baterai : s2mu005 fuel gauge @0x3b di I2C2 (0x11009000, SDA/SCL = GPIO51/52 fungsi 1). HANYA DIBACA.
 *  Pengaman: suhu >= j2_tmax (default 85 C) 3x berturut-turut, atau baterai <= 3% dan tidak diisi -> akhiri uji dgn unmount bersih (j2_halt_now).
 * Aktif bersama j2_battery=1; j2_sensors=0 mematikan.
 */
#include <pexpert/arm64/board_config.h>
#if defined(ARM64_BOARD_CONFIG_MT6737T)
#include <IOKit/IOService.h>
#include <IOKit/IOLib.h>
#include <pexpert/pexpert.h>
#include <kern/thread.h>

extern "C" vm_offset_t ml_io_map(vm_offset_t phys_addr, vm_size_t size);
extern "C" volatile uint32_t j2_halt_now;       /* bsd_init.c */
extern "C" volatile uint64_t j2_idle_abs[8];    /* osfmk/arm64/cpu.c, patch 5500 */
extern "C" volatile uint32_t j2_swap_count;     /* J2Display.cpp */
extern "C" volatile uint64_t j2_copy_abs;       /* J2Display.cpp: waktu menyalin piksel */
extern "C" void j2_battery_update(int permil, int mv, int ma, int decic);   /* J2Battery.cpp */

#define R32(b, o) (*(volatile uint32_t *)((b) + (o)))
#define R16(b, o) (*(volatile uint16_t *)((b) + (o)))
static volatile uint8_t *sPeri, *sAdc, *sPll, *sI2c, *sGpio;

/* ---------------- suhu ---------------- */

static int
j2_temp_raw(int sensor)
{
	uint32_t v = 0;
	int i;

	R32(sPll, 0x604) = (R32(sPll, 0x604) & ~0x37u) | (uint32_t)sensor;      /* [5:4]=0 penyangga hidup, [2:0] sensor */
	IODelay(200);
	R32(sAdc, 0x00c) = 1u << 11;                    /* CON1_CLR lalu CON1_SET: satu cuplikan segera */
	IODelay(20);
	R32(sAdc, 0x008) = 1u << 11;
	for (i = 0; i < 200; i++) {
		IODelay(10);
		v = R32(sAdc, 0x040);
		if (v & (1u << 12)) {
			break;
		}
	}
	R32(sAdc, 0x00c) = 1u << 11;
	return (v & (1u << 12)) ? (int)(v & 0xfff) : 0;
}

/* 0,1 C; nilai kalibrasi: ge 470 oe 474 degc 60 slope 0 vts 126/125/122 */
static int
j2_temp_decic(int raw, int sensor)
{
	static const int vts[3] = { 126, 125, 122 };
	const int oe = 474 - 512, gain = 10000 + ((470 - 512) * 10000) / 4096;
	int room = (((vts[sensor] + 3350 - oe) * 10000) / 4096) * 10000 / gain;
	int y = ((((raw - oe) * 10000) >> 12) * 10000) / gain - room;
	return 300 - (y * 15 / 18) * 100 / 165;
}

static int
j2_temp_max(int out[3])
{
	int best = -1000;
	for (int s = 0; s < 3; s++) {
		int raw = j2_temp_raw(s);
		out[s] = raw ? j2_temp_decic(raw, s) : -1000;
		if (out[s] > 0 && out[s] < 1300 && out[s] > best) {
			best = out[s];
		}
	}
	return best;
}

/* ---------------- I2C2, hanya FIFO ---------------- */

static void
fg_i2c_init(void)
{
	R16(sI2c, 0x50) = 1;                            /* softreset */
	IODelay(20);
	R16(sI2c, 0x40) = 3;                            /* open drain */
	R16(sI2c, 0x48) = 0;
	R16(sI2c, 0x20) = 19;                           /* 13,6 MHz / 2 / 20 = 340 kHz */
	R16(sI2c, 0x08) = 0;
}

static bool
fg_xfer(uint8_t *buf, int len, bool read)
{
	uint16_t st = 0;
	R16(sI2c, 0x10) = (1 << 3) | (1 << 5);
	R16(sI2c, 0x04) = (uint16_t)((0x3b << 1) | (read ? 1 : 0));
	R16(sI2c, 0x0c) = 0x1f;
	R16(sI2c, 0x38) = 1;
	R16(sI2c, 0x14) = (uint16_t)len;
	R16(sI2c, 0x18) = 1;
	for (int i = 0; !read && i < len; i++) {
		R16(sI2c, 0x00) = buf[i];
	}
	R16(sI2c, 0x24) = 1;
	for (int i = 0; i < 1000 && !(st & 0x7); i++) {
		IODelay(5);
		st = R16(sI2c, 0x0c);
	}
	if ((st & 0x7) != 1) {
		fg_i2c_init();
		return false;
	}
	for (int i = 0; read && i < len; i++) {
		buf[i] = (uint8_t)R16(sI2c, 0x00);
	}
	return true;
}

static bool
fg_read(uint8_t reg, uint16_t *val)
{
	uint8_t b[2] = { reg, 0 };
	if (!fg_xfer(b, 1, false) || !fg_xfer(b, 2, true)) {
		return false;
	}
	*val = (uint16_t)(b[0] | (b[1] << 8));
	return true;
}

/* ---------------- kecepatan CPU ---------------- */

extern "C" boolean_t ml_set_interrupts_enabled(boolean_t enable);

/* 64.000 penjumlahan berantai = 64.000 siklus di Cortex-A53; hasil tercepat dari 4 kali */
static uint32_t
j2_cpu_mhz(void)
{
	uint32_t best = 0;
	for (int k = 0; k < 4; k++) {
		uint64_t x = 0, ns = 0;
		boolean_t s = ml_set_interrupts_enabled(FALSE);
		uint64_t t0 = mach_absolute_time();
		for (int i = 0; i < 64; i++) {
			__asm__ volatile (".rept 1000\n\tadd %0, %0, #1\n\t.endr" : "+r"(x));
		}
		uint64_t t1 = mach_absolute_time();
		ml_set_interrupts_enabled(s);
		absolutetime_to_nanoseconds(t1 - t0, &ns);
		uint32_t mhz = ns ? (uint32_t)(64000ULL * 1000ULL / ns) : 0;
		if (mhz > best) {
			best = mhz;
		}
	}
	return best;
}

/* ---------------- thread ---------------- */

static void
j2_sensor_thread(void *arg __unused, wait_result_t wr __unused)
{
	uint32_t limit = 85, last_swap = 0;
	uint64_t last_copy = 0, last_t = 0, last_idle[4] = { 0 };
	int hot = 0, low = 0, peak = 0, bad = 0;

	PE_parse_boot_argn("j2_tmax", &limit, sizeof(limit));
	R32(sPeri, 0x10) = (1u << 27) | (1u << 25);     /* PDN0_CLR: AUXADC + I2C2 */
	IODelay(20);
	R32(sAdc, 0x094) |= 1u << 14;                   /* AUXADC_MISC: daya ADC */
	R32(sAdc, 0x000) &= ~(1u << 11);                /* bukan mode autoset */
	uint32_t m = R32(sGpio, 0x350);                 /* pin 50-54: 3 bit per pin; 51 dan 52 -> fungsi 1 */
	R32(sGpio, 0x350) = (m & ~((7u << 3) | (7u << 6))) | (1u << 3) | (1u << 6);
	fg_i2c_init();
	IOSleep(5);
	printf("j2sens: mulai, batas %u C, mode pin 50-54 0x%x -> 0x%x, TS_CON1 0x%x\n", limit, m, R32(sGpio, 0x350), R32(sPll, 0x604));

	for (uint32_t n = 0;; n++) {
		int t[3], mx = j2_temp_max(t);
		if (mx > peak) {
			peak = mx;
		}
		hot = (mx >= (int)limit * 10) ? hot + 1 : 0;
		if (hot == 3 && !j2_halt_now) {
			printf("j2sens: SUHU %d,%d C >= %u C -> akhiri uji\n", mx / 10, mx % 10, limit);
			j2_halt_now = 1;
		}
		if (n % 6 == 0) {                       /* tiap 30 dtk */
			uint16_t vb = 0, cu = 0, so = 0;
			bool ok = fg_read(0x04, &vb) && fg_read(0x06, &cu) && fg_read(0x08, &so);
			int mv = (int)(((uint32_t)vb * 1000) >> 13);
			int ma = (cu & 0x8000) ? (int)(((uint32_t)(0x10000 - cu) * 1000) >> 12) : -(int)(((uint32_t)cu * 1000) >> 12);
			int permil = (so & 0x8000) ? 0 : (int)(((uint32_t)so * 1000) >> 14);
			ok = ok && mv > 2800 && mv < 4600 && permil <= 1100;    /* tolak bacaan bus yg rusak */
			if (ok) {
				if (permil > 1000) {
					permil = 1000;
				}
				j2_battery_update(permil, mv, ma, mx > 0 ? mx : 250);
				low = (permil <= 30 && ma < 0 && mv < 3600) ? low + 1 : 0;
				if (low == 3 && !j2_halt_now) {
					printf("j2sens: BATERAI %d%% %d mV -> akhiri uji\n", permil / 10, mv);
					j2_halt_now = 1;
				}
			}
			uint64_t now = mach_absolute_time(), dt = 0, dc = 0, cp = j2_copy_abs;
			uint32_t sw = j2_swap_count, dn = sw - last_swap;
			absolutetime_to_nanoseconds(now - last_t, &dt);
			absolutetime_to_nanoseconds(cp - last_copy, &dc);
			if (n < 24 || n % 12 == 0 || (!ok && bad++ < 4)) {
				printf("j2sens: cpu %d/%d/%d (0,1 C) puncak %d; bat %s raw %x/%x/%x = %d mV %d mA %d permil; swap %u dlm %llu ms, salin %llu us/swap\n",
				    t[0], t[1], t[2], peak, ok ? "ok" : "GAGAL", vb, cu, so, mv, ma, permil,
				    dn, dt / 1000000ULL, dn ? dc / 1000ULL / dn : 0ULL);
			}
			uint32_t idle[4];
			for (int i = 0; i < 4; i++) {
				uint64_t a = j2_idle_abs[i];
				idle[i] = now > last_t ? (uint32_t)((a - last_idle[i]) * 100 / (now - last_t)) : 0;
				last_idle[i] = a;
			}
			if (n < 24 || n % 12 == 0) {
				printf("j2sens: istirahat inti %u/%u/%u/%u %%, CPU %u MHz, ARMPLL 0x%x/0x%x\n", idle[0], idle[1], idle[2], idle[3],
				    j2_cpu_mhz(), R32(sPll, 0x200), R32(sPll, 0x204));
			}
			last_swap = sw;
			last_copy = cp;
			last_t = now;
		}
		IOSleep(5000);
	}
}

class J2Sensors : public IOService {
	OSDeclareDefaultStructors(J2Sensors);
public:
	virtual bool start(IOService *provider) override;
};
OSDefineMetaClassAndStructors(J2Sensors, IOService);

bool
J2Sensors::start(IOService *provider)
{
	uint32_t bat = 0, on = 1;
	PE_parse_boot_argn("j2_battery", &bat, sizeof(bat));
	PE_parse_boot_argn("j2_sensors", &on, sizeof(on));
	if (!bat || !on || !IOService::start(provider)) {
		return false;
	}
	sPeri = (volatile uint8_t *)ml_io_map(0x10002000UL, 0x1000);
	sPll = (volatile uint8_t *)ml_io_map(0x10209000UL, 0x1000);
	sGpio = (volatile uint8_t *)ml_io_map(0x10211000UL, 0x1000);
	sAdc = (volatile uint8_t *)ml_io_map(0x11001000UL, 0x1000);
	sI2c = (volatile uint8_t *)ml_io_map(0x11009000UL, 0x1000);
	if (!sPeri || !sPll || !sGpio || !sAdc || !sI2c) {
		printf("j2sens: ml_io_map gagal\n");
		return false;
	}
	thread_t th;
	if (kernel_thread_start(j2_sensor_thread, NULL, &th) != KERN_SUCCESS) {
		return false;
	}
	thread_deallocate(th);
	return true;
}
#endif /* ARM64_BOARD_CONFIG_MT6737T */
