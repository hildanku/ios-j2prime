/*
 * ios-j2prime patch 4800: baterai PALSU (IOPMPowerSource) agar iOS tak menganggap baterai kosong.
 * Nilai tetap: 100%, daya luar tersambung, tidak mengisi. BUKAN pembacaan s2mu005 (fuel gauge I2C2 0x3b belum didukung),
 * jadi iOS tidak akan memperingatkan bila baterai asli habis. Diadaptasi dari `sweet` (SweetBattery.cpp, jalur statis).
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
private:
	void put(const char *key, OSObject *value);
	void putNumber(const char *key, uint32_t value);
};
OSDefineMetaClassAndStructors(J2Battery, IOPMPowerSource);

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
	return true;
}
#endif /* ARM64_BOARD_CONFIG_MT6737T */
