/*
 * ios-j2prime patch 4600: AppleDiagnosticDataAccessReadOnly tiruan (data pabrik/syscfg iPhone; perangkat ini tak punya).
 * Alasan [observasi, dump QEMU 2026-12-29]: libMobileGestalt membaca properti "AppleDiagnosticDataSysCfg" dari layanan IOKit
 * AppleDiagnosticDataAccessReadOnly; bila layanannya tak ada ia menunggu pencocokan IOKit (SpringBoard thread tertahan). Properti = CFData; libMobileGestalt
 * menuntut panjang > 0x17 dan magic 'SCfg' (0x53436667), selain itu ia memakai jalur 'tak ada data'. Jadi data 4 byte nol = ada tapi kosong.
 * Hanya MT6737T.
 */
#include <pexpert/arm64/board_config.h>
#if defined(ARM64_BOARD_CONFIG_MT6737T)
#include <IOKit/IOService.h>
#include <IOKit/IOLib.h>

class AppleDiagnosticDataAccessReadOnly : public IOService {
	OSDeclareDefaultStructors(AppleDiagnosticDataAccessReadOnly);

public:
	bool start(IOService *provider) APPLE_KEXT_OVERRIDE;
};
OSDefineMetaClassAndStructors(AppleDiagnosticDataAccessReadOnly, IOService);

bool
AppleDiagnosticDataAccessReadOnly::start(IOService *provider)
{
	uint32_t kosong = 0;
	if (!IOService::start(provider)) {
		return false;
	}
	setProperty("AppleDiagnosticDataSysCfg", &kosong, sizeof(kosong));
	registerService();
	printf("j2diag: AppleDiagnosticDataAccessReadOnly aktif (kosong)\n");
	return true;
}
#endif
