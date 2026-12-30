/*
 * ios-j2prime patch 4800/5400: sumber daya IOPMPowerSource. Mulai dgn nilai palsu 100%; J2Sensors.cpp lalu mengisinya
 * dgn bacaan s2mu005 asli lewat j2_battery_update(). Bila pembacaan gagal, nilai palsu yang tersisa. Diadaptasi dari `sweet` (SweetBattery.cpp, jalur statis).
 * Aktif hanya dgn boot-arg j2_battery=1.
 */
#include <pexpert/arm64/board_config.h>
#if defined(ARM64_BOARD_CONFIG_MT6737T)
#include <IOKit/IOLib.h>
#include <IOKit/pwr_mgt/IOPMPowerSource.h>
#include <libkern/c++/OSCollectionIterator.h>
#include <pexpert/pexpert.h>

#define J2_BATT_MAH  2600
#define J2_BATT_MV   4200

class J2Battery : public IOPMPowerSource {
	OSDeclareDefaultStructors(J2Battery);
public:
	virtual bool init(OSDictionary *dictionary) override;
	virtual bool start(IOService *provider) override;
	void update(int permil, int mv, int ma, int decic);
private:
	void put(const char *key, OSObject *value);
	void putNumber(const char *key, uint32_t value);
};
OSDefineMetaClassAndStructors(J2Battery, IOPMPowerSource);
static J2Battery *gBattery;

bool
J2Battery::init(OSDictionary *dictionary)
{
	/* IOPMPowerSource hanya menimpa init(void); IOCatalogue memanggil init(dict): jalankan yg asli lalu salin personality */
	if (!IOPMPowerSource::init()) {
		return false;
	}
	OSCollectionIterator *it = dictionary ? OSCollectionIterator::withCollection(dictionary) : NULL;
	if (it) {
		while (OSObject *object = it->getNextObject()) {
			const OSSymbol *key = OSDynamicCast(OSSymbol, object);
			if (key) {
				setProperty(key, dictionary->getObject(key));
			}
		}
		it->release();
	}
	return true;
}

void
J2Battery::put(const char *key, OSObject *value)
{
	const OSSymbol *symbol = OSSymbol::withCString(key);
	if (symbol) {
		setPSProperty(symbol, value);
		symbol->release();
	}
}

void
J2Battery::putNumber(const char *key, uint32_t value)
{
	OSNumber *number = OSNumber::withNumber(value, 32);
	if (number) {
		put(key, number);
		number->release();
	}
}

bool
J2Battery::start(IOService *provider)
{
	uint32_t v = 0;
	if (!PE_parse_boot_argn("j2_battery", &v, sizeof(v)) || !v || !IOPMPowerSource::start(provider)) {
		return false;
	}
	setBatteryInstalled(true);
	setCurrentCapacity(J2_BATT_MAH);
	setMaxCapacity(J2_BATT_MAH);
	setExternalConnected(true);
	setExternalChargeCapable(true);
	setIsCharging(false);
	setAtWarnLevel(false);
	setAtCriticalLevel(false);
	setVoltage(J2_BATT_MV);
	setAmperage(0);
	setTimeRemaining(-1);
	setCycleCount(0);
	put("FullyCharged", kOSBooleanTrue);
	put("AppleRawExternalConnected", kOSBooleanTrue);
	putNumber("AppleRawCurrentCapacity", J2_BATT_MAH);
	putNumber("AppleRawMaxCapacity", J2_BATT_MAH);
	putNumber("DesignCapacity", J2_BATT_MAH);
	putNumber("InstantAmperage", 0);
	putNumber("Temperature", 2500);   /* 25,00 C; tetap, bukan terukur */
	updateStatus();
	registerService();
	IOLog("j2batt: baterai palsu 100%% terdaftar\n");
	gBattery = this;
	return true;
}

void
J2Battery::update(int permil, int mv, int ma, int decic)
{
	bool full = permil >= 995, ext = ma >= 0;       /* arus tak keluar dari baterai = ada daya luar */
	uint32_t cap = (uint32_t)(J2_BATT_MAH * permil / 1000);
	setCurrentCapacity(cap);
	setExternalConnected(ext);
	setExternalChargeCapable(ext);
	setIsCharging(ext && !full);
	setAtWarnLevel(!ext && permil <= 100);
	setAtCriticalLevel(!ext && permil <= 40);
	setVoltage((unsigned int)mv);
	setAmperage(ma);
	put("FullyCharged", (ext && full) ? kOSBooleanTrue : kOSBooleanFalse);
	put("AppleRawExternalConnected", ext ? kOSBooleanTrue : kOSBooleanFalse);
	putNumber("AppleRawCurrentCapacity", cap);
	putNumber("InstantAmperage", (uint32_t)ma);
	(void)decic;                                    /* suhu CPU bukan suhu baterai: "Temperature" tetap 25 C */
	settingsChangedSinceUpdate = true;
	updateStatus();
}

extern "C" void j2_battery_update(int permil, int mv, int ma, int decic);
extern "C" void
j2_battery_update(int permil, int mv, int ma, int decic)
{
	if (gBattery != NULL) {
		gBattery->update(permil, mv, ma, decic);
	}
}
#endif /* ARM64_BOARD_CONFIG_MT6737T */
