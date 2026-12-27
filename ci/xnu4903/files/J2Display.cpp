/*
 * ios-j2prime patch 4000: IOMobileFramebuffer + IOCoreSurfaceRoot bawaan kernel (TAHAP A: tolerant + log).
 * Tujuan tahap A: backboardd/QuartzCore menemukan layanan kelas IOMobileFramebuffer (nama kelas; subkelas apa pun cocok) dan
 * IOCoreSurfaceRoot, membuka user client, dan SEMUA selektor yang dipanggil tercatat (printf `j2fb:`/`j2sf:`) supaya ABI iOS 12
 * yang belum diketahui (struct swap 0x278 B, ABI IOSurface) bisa dibaca dari log HP/QEMU. Rancangan: DISPLAY-DESIGN.md.
 * Layar: framebuffer loader (boot_args Video, PA 0x7fafe000, 540x960 ARGB8888) dipetakan write-combine.
 * Aktif hanya dengan boot-arg j2_display=1 (tanpa itu start() menolak -> perilaku lama). Hanya MT6737T.
 */
#include <pexpert/arm64/board_config.h>
#if defined(ARM64_BOARD_CONFIG_MT6737T)
#include <IOKit/IOService.h>
#include <IOKit/IOUserClient.h>
#include <IOKit/IOKitKeys.h>
#include <IOKit/IOLib.h>
#include <IOKit/IOLocks.h>
#include <IOKit/IOMemoryDescriptor.h>
#include <pexpert/pexpert.h>
#include <sys/proc.h>
#include <kern/clock.h>
#include <libkern/c++/OSNumber.h>

#define J2D_MAX_SEL 128

static bool
j2d_enabled(void)
{
	uint32_t v = 0;
	return PE_parse_boot_argn("j2_display", &v, sizeof(v)) && v != 0;
}

/* log satu kali per (kelas, selektor); `tag` = "j2fb" atau "j2sf" */
static void
j2d_log_sel(const char *tag, uint64_t *seen, uint32_t sel, IOExternalMethodArguments *a, IOReturn ret)
{
	if (sel < 64 && (*seen & (1ULL << sel))) {
		return;
	}
	if (sel < 64) {
		*seen |= 1ULL << sel;
	}
	char name[32];
	proc_selfname(name, sizeof(name));
	printf("%s: %s sel %u scalar-in %u struct-in %u scalar-out %u struct-out %u -> 0x%x\n", tag, name, sel,
	    a->scalarInputCount, a->structureInputSize, a->scalarOutputCount, a->structureOutputSize, ret);
	for (uint32_t i = 0; i < a->scalarInputCount && i < 8; i++) {
		printf("%s:   in[%u]=0x%llx\n", tag, i, a->scalarInput[i]);
	}
	if (a->structureInput != NULL && a->structureInputSize) {
		const uint32_t *w = (const uint32_t *)a->structureInput;
		uint32_t n = a->structureInputSize / 4;
		for (uint32_t i = 0; i < n && i < 160; i += 8) {
			printf("%s:   s[%03x] %08x %08x %08x %08x %08x %08x %08x %08x\n", tag, i * 4, w[i],
			    i + 1 < n ? w[i + 1] : 0, i + 2 < n ? w[i + 2] : 0, i + 3 < n ? w[i + 3] : 0,
			    i + 4 < n ? w[i + 4] : 0, i + 5 < n ? w[i + 5] : 0, i + 6 < n ? w[i + 6] : 0,
			    i + 7 < n ? w[i + 7] : 0);
		}
	}
}

/* ---------------- IOMobileFramebuffer ---------------- */

class IOMobileFramebuffer : public IOService {
	OSDeclareDefaultStructors(IOMobileFramebuffer);
};
OSDefineMetaClassAndStructors(IOMobileFramebuffer, IOService);

class AppleCLCD : public IOMobileFramebuffer {
	OSDeclareDefaultStructors(AppleCLCD);

public:
	uint64_t fPhys;
	uint32_t fWidth, fHeight, fRowBytes, fSwapID;
	IOMemoryDescriptor *fMem;
	IOMemoryMap *fMap;
	uint64_t fSeen;
	bool start(IOService *provider) APPLE_KEXT_OVERRIDE;
};
OSDefineMetaClassAndStructors(AppleCLCD, IOMobileFramebuffer);

class IOMobileFramebufferUserClient : public IOUserClient {
	OSDeclareDefaultStructors(IOMobileFramebufferUserClient);

public:
	AppleCLCD *fFB;
	task_t fTask;
	bool initWithTask(task_t owningTask, void *securityID, UInt32 type) APPLE_KEXT_OVERRIDE;
	bool start(IOService *provider) APPLE_KEXT_OVERRIDE;
	IOReturn clientClose(void) APPLE_KEXT_OVERRIDE;
	IOReturn registerNotificationPort(mach_port_t port, UInt32 type, io_user_reference_t refCon) APPLE_KEXT_OVERRIDE;
	IOReturn externalMethod(uint32_t selector, IOExternalMethodArguments *args, IOExternalMethodDispatch *dispatch,
	    OSObject *target, void *reference) APPLE_KEXT_OVERRIDE;
};
OSDefineMetaClassAndStructors(IOMobileFramebufferUserClient, IOUserClient);

bool
AppleCLCD::start(IOService *provider)
{
	PE_Video video;
	if (!j2d_enabled() || !IOService::start(provider)) {
		return false;
	}
	PE_current_console(&video);
	fPhys = video.v_baseAddr;
	fWidth = (uint32_t)video.v_width;
	fHeight = (uint32_t)video.v_height;
	fRowBytes = (uint32_t)video.v_rowBytes;
	if (fPhys == 0 || fWidth == 0 || fHeight == 0) {
		printf("j2fb: tak ada framebuffer boot\n");
		return false;
	}
	fMem = IOMemoryDescriptor::withPhysicalAddress((IOPhysicalAddress)fPhys, (IOByteCount)fRowBytes * fHeight, kIODirectionOutIn);
	if (fMem != NULL) {
		fMap = fMem->map(kIOMapInhibitCache | kIOMapAnywhere);
	}
	setProperty(kIOUserClientClassKey, "IOMobileFramebufferUserClient");
	setProperty("external", false);
	registerService();
	printf("j2fb: AppleCLCD %ux%u pitch %u PA 0x%llx peta=%s\n", fWidth, fHeight, fRowBytes, fPhys, fMap ? "ok" : "gagal");
	return true;
}

bool
IOMobileFramebufferUserClient::initWithTask(task_t owningTask, void *securityID, UInt32 type)
{
	char name[32];
	proc_selfname(name, sizeof(name));
	printf("j2fb: %s membuka user client tipe %u\n", name, (unsigned)type);
	if (!IOUserClient::initWithTask(owningTask, securityID, type)) {
		return false;
	}
	fTask = owningTask;
	return true;
}

bool
IOMobileFramebufferUserClient::start(IOService *provider)
{
	fFB = OSDynamicCast(AppleCLCD, provider);
	return fFB != NULL && IOUserClient::start(provider);
}

IOReturn
IOMobileFramebufferUserClient::clientClose(void)
{
	terminate();
	return kIOReturnSuccess;
}

IOReturn
IOMobileFramebufferUserClient::registerNotificationPort(mach_port_t port, UInt32 type, io_user_reference_t refCon)
{
	char name[32];
	proc_selfname(name, sizeof(name));
	printf("j2fb: %s registerNotificationPort tipe %u refcon 0x%llx\n", name, (unsigned)type, refCon);
	return kIOReturnSuccess;
}

IOReturn
IOMobileFramebufferUserClient::externalMethod(uint32_t selector, IOExternalMethodArguments *args,
    IOExternalMethodDispatch *dispatch, OSObject *target, void *reference)
{
	IOReturn ret = kIOReturnSuccess;
	uint64_t out[2] = { 0, 0 };
	uint32_t outCount = 0;

	switch (selector) {
	case 3:  /* GetLayerDefaultSurface: belum ada IOSurface -> tidak didukung */
		ret = kIOReturnUnsupported;
		break;
	case 4:  /* SwapBegin -> id swap */
		out[0] = ++fFB->fSwapID;
		outCount = 1;
		break;
	case 5:  /* SwapEnd (struct 632 B): tahap A hanya dicatat */
		break;
	case 7:  /* GetID */
		out[0] = 0;
		outCount = 1;
		break;
	case 8:  /* GetDisplaySize */
		out[0] = fFB->fWidth;
		out[1] = fFB->fHeight;
		outCount = 2;
		break;
	case 0x4d: /* GetCurrentAbsoluteTime */
		out[0] = mach_absolute_time();
		outCount = 1;
		break;
	default:
		break;
	}
	for (uint32_t i = 0; i < args->scalarOutputCount; i++) {
		args->scalarOutput[i] = i < outCount ? out[i] : 0;
	}
	if (args->structureOutputDescriptor == NULL && args->structureOutput != NULL) {
		bzero(args->structureOutput, args->structureOutputSize);
	}
	j2d_log_sel("j2fb", &fFB->fSeen, selector, args, ret);
	return ret;
}

/* ---------------- IOCoreSurfaceRoot (stub pencatat) ---------------- */

class IOCoreSurfaceRoot : public IOService {
	OSDeclareDefaultStructors(IOCoreSurfaceRoot);

public:
	uint64_t fSeen;
	bool start(IOService *provider) APPLE_KEXT_OVERRIDE;
};
OSDefineMetaClassAndStructors(IOCoreSurfaceRoot, IOService);

class IOSurfaceRootUserClient : public IOUserClient {
	OSDeclareDefaultStructors(IOSurfaceRootUserClient);

public:
	IOCoreSurfaceRoot *fRoot;
	bool start(IOService *provider) APPLE_KEXT_OVERRIDE;
	IOReturn clientClose(void) APPLE_KEXT_OVERRIDE;
	IOReturn externalMethod(uint32_t selector, IOExternalMethodArguments *args, IOExternalMethodDispatch *dispatch,
	    OSObject *target, void *reference) APPLE_KEXT_OVERRIDE;
};
OSDefineMetaClassAndStructors(IOSurfaceRootUserClient, IOUserClient);

bool
IOCoreSurfaceRoot::start(IOService *provider)
{
	if (!j2d_enabled() || !IOService::start(provider)) {
		return false;
	}
	setProperty(kIOUserClientClassKey, "IOSurfaceRootUserClient");
	registerService();
	printf("j2sf: IOCoreSurfaceRoot aktif (stub pencatat)\n");
	return true;
}

bool
IOSurfaceRootUserClient::start(IOService *provider)
{
	fRoot = OSDynamicCast(IOCoreSurfaceRoot, provider);
	return fRoot != NULL && IOUserClient::start(provider);
}

IOReturn
IOSurfaceRootUserClient::clientClose(void)
{
	terminate();
	return kIOReturnSuccess;
}

IOReturn
IOSurfaceRootUserClient::externalMethod(uint32_t selector, IOExternalMethodArguments *args,
    IOExternalMethodDispatch *dispatch, OSObject *target, void *reference)
{
	IOReturn ret = kIOReturnUnsupported;   /* ABI IOSurface iOS 12 belum diketahui: catat saja */
	j2d_log_sel("j2sf", &fRoot->fSeen, selector, args, ret);
	return ret;
}
#endif /* ARM64_BOARD_CONFIG_MT6737T */
