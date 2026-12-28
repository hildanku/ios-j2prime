/*
 * ios-j2prime patch 4400: AppleKeyStore bawaan kernel (tanpa SEP): perangkat tanpa passcode, keybag sistem selalu terbuka.
 * Alasan [observasi, thread dump QEMU/HP 2026-12-28]: containermanagerd, com.apple.datamigrator (dan lewat mereka SpringBoard/backboardd)
 * macet di `_copy_aks_client_connection` (MobileKeyBag/libaks) yg menunggu layanan IOKit "AppleKeyStore" muncul (CFRunLoop + notifikasi
 * pencocokan); iotrace: `IOProviderClass=AppleKeyStore n=0`. Dasar: SweetKeyStore.cpp proyek `sweet` (ABI iOS 16); penomoran selektor
 * libaks iOS 12 hasil `scripts/dsc_ioconnect_j2.py MobileKeyBag` ternyata sama utk yg dipakai di sini: 0 open, 2 create, 3 save, 4 unload,
 * 5 set_system, 6 load, 7 get_lock_state, 9 unlock_device, 0xa/0xb wrap/unwrap, 0xc/0xd unlock/lock bag, 0xe get_system, 0x11 device_state,
 * 0x1a/0x1b assert hold/drop, 0x1e/0x1f set/get configuration, 0x37 unload_session_bags, 0x60/0x61 assert promote/consume.
 * Selektor lain: kIOReturnUnsupported + log (printf j2aks:). Aktif hanya dgn boot-arg j2_keystore=1. Hanya MT6737T.
 */
#include <pexpert/arm64/board_config.h>
#if defined(ARM64_BOARD_CONFIG_MT6737T)
#include <IOKit/IOService.h>
#include <IOKit/IOUserClient.h>
#include <IOKit/IOKitKeys.h>
#include <IOKit/IOLib.h>
#include <IOKit/IOMemoryDescriptor.h>
#include <pexpert/pexpert.h>
#include <sys/proc.h>

#define J2_AKS_SYSTEM_HANDLE 0
#define J2_AKS_LOCK_STATE    0x4   /* bit 2 = 'unlocked since boot'; bit kunci lain bersih = terbuka */

class AppleKeyStore : public IOService {
	OSDeclareDefaultStructors(AppleKeyStore);

public:
	bool start(IOService *provider) APPLE_KEXT_OVERRIDE;
};
OSDefineMetaClassAndStructors(AppleKeyStore, IOService);

bool
AppleKeyStore::start(IOService *provider)
{
	uint32_t v = 0;
	if (!(PE_parse_boot_argn("j2_keystore", &v, sizeof(v)) && v) || !IOService::start(provider)) {
		return false;
	}
	setProperty(kIOUserClientClassKey, "AppleKeyStoreUserClient");
	registerService();
	printf("j2aks: AppleKeyStore aktif (tanpa passcode, terbuka)\n");
	return true;
}

class AppleKeyStoreUserClient : public IOUserClient {
	OSDeclareDefaultStructors(AppleKeyStoreUserClient);

public:
	uint64_t fSeen[2];
	IOReturn clientClose(void) APPLE_KEXT_OVERRIDE;
	IOReturn externalMethod(uint32_t selector, IOExternalMethodArguments *args, IOExternalMethodDispatch *dispatch,
	    OSObject *target, void *reference) APPLE_KEXT_OVERRIDE;
};
OSDefineMetaClassAndStructors(AppleKeyStoreUserClient, IOUserClient);

IOReturn
AppleKeyStoreUserClient::clientClose(void)
{
	terminate();
	return kIOReturnSuccess;
}

static IOReturn
j2_aks_struct_out(IOExternalMethodArguments *args, const void *buf, uint32_t len)
{
	if (args->structureOutputDescriptor != NULL) {
		if (len > args->structureOutputDescriptor->getLength()) {
			return kIOReturnNoSpace;
		}
		args->structureOutputDescriptor->writeBytes(0, buf, len);
		args->structureOutputDescriptorSize = len;
		return kIOReturnSuccess;
	}
	if (args->structureOutput == NULL || len > args->structureOutputSize) {
		return kIOReturnNoSpace;
	}
	memcpy(args->structureOutput, buf, len);
	args->structureOutputSize = len;
	return kIOReturnSuccess;
}

/* SEQUENCE { UTF8String key, INTEGER value } (bentuk pendek) */
static uint32_t
j2_aks_der_pair(uint8_t *p, const char *key, uint8_t value)
{
	uint32_t klen = (uint32_t)strlen(key);
	uint32_t n = 0;
	p[n++] = 0x30;
	p[n++] = (uint8_t)(2 + klen + 3);
	p[n++] = 0x0c;
	p[n++] = (uint8_t)klen;
	memcpy(p + n, key, klen);
	n += klen;
	p[n++] = 0x02;
	p[n++] = 0x01;
	p[n++] = value;
	return n;
}

/* Device state: SET berisi pasangan kunci/INTEGER yg dibaca libaks decode_extended_state. */
static IOReturn
j2_aks_device_state(IOExternalMethodArguments *args)
{
	static const struct {
		const char *key;
		uint8_t value;
	} fields[] = {
		{ "ss", J2_AKS_LOCK_STATE }, { "sls", 0 }, { "sb", 0 }, { "sfa", 0 },
		{ "sgs", 0 }, { "sas", 0 }, { "sgpe", 0 }, { "srcd", 0 },
	};
	uint8_t buf[128];
	uint32_t n = 2;
	for (unsigned int i = 0; i < sizeof(fields) / sizeof(fields[0]); i++) {
		n += j2_aks_der_pair(buf + n, fields[i].key, fields[i].value);
	}
	buf[0] = 0x31;
	buf[1] = (uint8_t)(n - 2);
	return j2_aks_struct_out(args, buf, n);
}

IOReturn
AppleKeyStoreUserClient::externalMethod(uint32_t selector, IOExternalMethodArguments *args,
    IOExternalMethodDispatch *dispatch, OSObject *target, void *reference)
{
	IOReturn ret = kIOReturnSuccess;
	uint32_t out_scalars = args->scalarOutputCount;

	switch (selector) {
	case 0:      /* open */
	case 3:      /* save bag */
	case 4:      /* unload bag */
	case 5:      /* set system (passcode) */
	case 6:      /* load bag */
	case 9:      /* unlock device */
	case 0xc:    /* unlock bag */
	case 0xd:    /* lock bag */
	case 0x1a:   /* assert hold */
	case 0x1b:   /* assert drop */
	case 0x1e:   /* set configuration */
	case 0x37:   /* unload session bags */
	case 0x60:   /* assert promote */
	case 0x61:   /* assert consume */
	case 0x21:   /* stash create */
	case 0x22:   /* stash load  [observasi: com.apple.datamigrator memanggil, sebelumnya kIOReturnUnsupported] */
	case 0x23:   /* [observasi: SpringBoard memanggil; arti belum diketahui] */
	case 0x24:   /* stash commit */
	case 0x25:   /* stash destroy */
	case 0x33:   /* stash enable */
	case 0x35:   /* stash persist */
	case 0x36:   /* stash escrow */
		for (uint32_t i = 0; i < out_scalars; i++) {
			args->scalarOutput[i] = 0;
		}
		break;
	case 0xe:    /* get system -> handle */
		if (out_scalars < 1) {
			ret = kIOReturnBadArgument;
			break;
		}
		args->scalarOutput[0] = J2_AKS_SYSTEM_HANDLE;
		args->scalarOutputCount = 1;
		break;
	case 7:      /* get lock state */
		if (out_scalars < 1) {
			ret = kIOReturnBadArgument;
			break;
		}
		args->scalarOutput[0] = J2_AKS_LOCK_STATE;
		args->scalarOutputCount = 1;
		break;
	case 0x11:   /* get device state (DER) */
		args->scalarOutputCount = 0;
		ret = j2_aks_device_state(args);
		break;
	case 0x1f:   /* get configuration */
		for (uint32_t i = 0; i < out_scalars; i++) {
			args->scalarOutput[i] = 0;
		}
		if (args->structureOutputDescriptor == NULL && args->structureOutput != NULL) {
			bzero(args->structureOutput, args->structureOutputSize);
		}
		break;
	default:
		ret = kIOReturnUnsupported;
		break;
	}
	if (selector < 128 && !(fSeen[selector >> 6] & (1ULL << (selector & 63)))) {
		char name[32];
		fSeen[selector >> 6] |= 1ULL << (selector & 63);
		proc_selfname(name, sizeof(name));
		printf("j2aks: %s sel 0x%x sin %u stin %u sout %u stout %u -> 0x%x\n", name, selector, args->scalarInputCount,
		    args->structureInputSize, out_scalars, args->structureOutputSize, ret);
	}
	return ret;
}
#endif /* ARM64_BOARD_CONFIG_MT6737T */
