/*
 * ios-j2prime patch 4000: IOMobileFramebuffer (AppleCLCD) + IOCoreSurfaceRoot bawaan kernel untuk iOS 12.5.8, MT6737T.
 * Dasar: kerangka proyek `sweet` (ABI iOS 16) yang disesuaikan dgn ABI iOS 12 hasil bongkar dyld cache (DISPLAY-DESIGN.md, bag. 7):
 *  IOSurface (IOCoreSurfaceRoot, tipe 0): sel 0xd batas (struct out 0x18, u16 +0x16 = 1), 0 buat (struct in = dict biner dari
 *  IOCFSerialize), 1 lepas(id), 2 lock {id,opsi,?}->hasil, 3 unlock, 4 cari(id)->hasil, 0x21 cari-dari-port, 0x22 buat-port(id)->port.
 *  Hasil = 0x50 B header + n plane x 108 B (n>=1 untuk panjang): +0 alamat data (klien), +8 halaman state (seed +0xc), +0x18 id,
 *  +0x1c alloc, +0x20 lebar, +0x24 tinggi, +0x28 bytes/baris, +0x2c offset, +0x30 pixelformat, +0x38 jumlah plane, +0x40 bpe(u16),
 *  +0x42 ew, +0x43 eh, +0x44 cache; plane: +0 lebar +4 tinggi +0xc offset +0x10 bpr +0x14 ukuran +0x18 bpe(u16) +0x1a ew +0x1b eh.
 *  IOMobileFramebuffer: sel 3 GetLayerDefaultSurface, 4 SwapBegin, 5 SwapEnd (struct 0x278: +0x40 id swap, +0x44+4l id surface,
 *  +0x50+16l rect A (src x,y,w,h), +0x80+4l valid, +0x98+16l rect B (dst x,y,w,h), +0xc8 mask layer, 3 layer), 6 SwapWait,
 *  7 GetID, 8 GetDisplaySize, 0x48 notifikasi [func,refcon,type,0]. Swap = salin CPU ke framebuffer loader (540x960 ARGB8888).
 * Aktif hanya dgn boot-arg j2_display=1. Hanya MT6737T. Semua selektor/struct baru tercatat (printf j2fb:/j2sf:) utk iterasi.
 */
#include <pexpert/arm64/board_config.h>
#if defined(ARM64_BOARD_CONFIG_MT6737T)
#include <IOKit/IOService.h>
#include <IOKit/IOUserClient.h>
#include <IOKit/IOKitKeys.h>
#include <IOKit/IOLib.h>
#include <IOKit/IOLocks.h>
#include <IOKit/IOMemoryDescriptor.h>
#include <IOKit/IOBufferMemoryDescriptor.h>
#include <IOKit/IOWorkLoop.h>
#include <IOKit/IOTimerEventSource.h>
#include <libkern/c++/OSArray.h>
#include <libkern/c++/OSDictionary.h>
#include <libkern/c++/OSNumber.h>
#include <libkern/c++/OSUnserialize.h>
#include <libkern/OSAtomic.h>
#include <pexpert/pexpert.h>
#include <sys/proc.h>
#include <kern/clock.h>
#include <IOKit/system.h>
#include <mach/vm_param.h>

#define J2_MAX_PLANES   32
#define J2_PLANE_SIZE   108
#define J2_HDR_SIZE     0x50
#define J2_MAX_ID       4096
#define J2_MAX_DIM      8192
#define J2_MAX_ALLOC    (64u << 20)
#define J2_WIRED_MAX    (320ull << 20)
#define J2_RING_MAX     32
#define J2_RING_MIN_SZ  (1u << 20)
#define J2_ROW_ALIGN    64
#define J2_FB_LAYERS    3
#define J2_SWAP_SIZE    0x278
#define J2_FMT_BGRA     0x42475241

static bool
j2d_enabled(void)
{
	uint32_t v = 0;
	return PE_parse_boot_argn("j2_display", &v, sizeof(v)) && v != 0;
}

static void
j2d_log_sel(const char *tag, uint64_t *seen, uint32_t sel, IOExternalMethodArguments *a, IOReturn ret)
{
	if (sel < 64 && (*seen & (1ULL << sel))) {
		return;
	}
	static uint32_t big;                    /* sel 72 dipanggil terus (#37): jangan membanjiri ring log */
	if (sel < 64) {
		*seen |= 1ULL << sel;
	} else if (big++ >= 8) {
		return;
	}
	char name[32];
	proc_selfname(name, sizeof(name));
	printf("%s: %s sel %u sin %u stin %u sout %u stout %u -> 0x%x\n", tag, name, sel, a->scalarInputCount,
	    a->structureInputSize, a->scalarOutputCount, a->structureOutputSize, ret);
	for (uint32_t i = 0; i < a->scalarInputCount && i < 6; i++) {
		printf("%s:   in[%u]=0x%llx\n", tag, i, a->scalarInput[i]);
	}
}

static void put32(uint8_t *p, uint32_t off, uint32_t v) { memcpy(p + off, &v, 4); }
static void put64(uint8_t *p, uint32_t off, uint64_t v) { memcpy(p + off, &v, 8); }
static uint32_t get32(const uint8_t *p, uint32_t off) { uint32_t v; memcpy(&v, p + off, 4); return v; }

/* ---------------- permukaan (IOSurface) ---------------- */

struct j2_plane {
	uint32_t width, height, bytesPerRow, offset, size;
	uint16_t bytesPerElement;
	uint8_t elementWidth, elementHeight;
};

class J2Surface : public OSObject {
	OSDeclareDefaultStructors(J2Surface);

public:
	uint32_t id;
	uint32_t width, height, bytesPerRow, offset, pixelFormat, allocSize, cacheMode, planeCount;
	uint16_t bytesPerElement;
	uint8_t elementWidth, elementHeight;
	struct j2_plane planes[J2_MAX_PLANES];
	IOMemoryDescriptor *memory;
	IOOptionBits mapCache;
	IOBufferMemoryDescriptor *state;
	IOMemoryMap *kernelMap;
	bool wired;
	bool aliased;
	uint32_t seq;

	bool init() APPLE_KEXT_OVERRIDE { return OSObject::init(); }
	void free() APPLE_KEXT_OVERRIDE;
	uintptr_t kernelAddress();
};
OSDefineMetaClassAndStructors(J2Surface, OSObject);

static IOLock *j2_lock;
static J2Surface *j2_table[J2_MAX_ID];
static uint32_t j2_users[J2_MAX_ID];
static uint32_t j2_next_id = 1;
static uint64_t j2_wired;
static uint32_t j2_selcnt[256];
static uint32_t j2_creates;
static uint32_t j2_releases_ok, j2_releases_miss;
/* Mitigasi kebocoran halaman layar (patch 4500): CoreAnimation di backboardd membuat 1 IOSurface baru per frame dan tak pernah
 * melepasnya (sel 1 = 0). Memori halaman backboardd ukuran layar didaur ulang lewat cincin N blok (boot-arg j2_sfring=N, 0 = mati):
 * surface ke-k memakai blok memori yang sama dgn surface ke-(k-N). Id/pemetaan klien tetap unik; hanya isi piksel yang dipakai bersama. */
static IOBufferMemoryDescriptor *j2_ring[J2_RING_MAX];
static uint32_t j2_ring_n;          /* jumlah surface cincin yg sudah dibuat */
static uint32_t j2_ring_alias;      /* berapa kali blok dipakai ulang */
static uint32_t j2_ring_size;       /* N (dibaca sekali) */
static uint32_t j2_old_swaps;       /* swap atas surface yg lebih tua dari N create cincin (diagnostik: CA memakai ulang yg lama?) */

static uint32_t
j2_ring_cfg(void)
{
	static bool done;
	if (!done) {
		uint32_t v = 0;
		if (!PE_parse_boot_argn("j2_sfring", &v, sizeof(v))) {
			v = 0;
		}
		j2_ring_size = v > J2_RING_MAX ? J2_RING_MAX : v;
		done = true;
	}
	return j2_ring_size;
}

void
J2Surface::free()
{
	if (wired) {
		OSAddAtomic64(-(SInt64)allocSize, (volatile SInt64 *)&j2_wired);
	}
	OSSafeReleaseNULL(kernelMap);
	OSSafeReleaseNULL(memory);
	OSSafeReleaseNULL(state);
	OSObject::free();
}

uintptr_t
J2Surface::kernelAddress()
{
	IOBufferMemoryDescriptor *b = OSDynamicCast(IOBufferMemoryDescriptor, memory);
	if (b != NULL) {
		return (uintptr_t)b->getBytesNoCopy();
	}
	IOLockLock(j2_lock);
	if (kernelMap == NULL && memory != NULL) {
		kernelMap = memory->map(kIOMapWriteCombineCache);
	}
	IOLockUnlock(j2_lock);
	return kernelMap != NULL ? (uintptr_t)kernelMap->getVirtualAddress() : 0;
}

static void
j2_init_lock(void)
{
	if (j2_lock == NULL) {
		IOLock *l = IOLockAlloc();
		if (!OSCompareAndSwapPtr(NULL, l, (void * volatile *)&j2_lock)) {
			IOLockFree(l);
		}
	}
}

static uint32_t *
j2_seed(J2Surface *s)
{
	return (uint32_t *)((uint8_t *)s->state->getBytesNoCopy() + 0xc);
}

static bool
j2_insert_locked(J2Surface *s)
{
	for (uint32_t n = 0; n < J2_MAX_ID - 1; n++) {
		uint32_t id = j2_next_id;
		j2_next_id = id + 1 < J2_MAX_ID ? id + 1 : 1;
		if (j2_table[id] == NULL) {
			s->id = id;
			s->retain();
			j2_table[id] = s;
			j2_users[id] = 1;
			*(uint64_t *)s->state->getBytesNoCopy() = id;
			return true;
		}
	}
	return false;
}

static bool
j2_get(J2Surface *s)
{
	bool ok = true;
	IOLockLock(j2_lock);
	if (j2_table[s->id] == s) {
		j2_users[s->id]++;
	} else if (j2_table[s->id] == NULL) {
		s->retain();
		j2_table[s->id] = s;
		j2_users[s->id] = 1;
	} else {
		ok = false;
	}
	IOLockUnlock(j2_lock);
	return ok;
}

static void
j2_put(J2Surface *s)
{
	bool drop = false;
	IOLockLock(j2_lock);
	if (j2_table[s->id] == s && --j2_users[s->id] == 0) {
		j2_table[s->id] = NULL;
		drop = true;
	}
	IOLockUnlock(j2_lock);
	if (drop) {
		s->release();
	}
}

static J2Surface *
j2_copy(uint32_t id)
{
	J2Surface *s = NULL;
	if (id == 0 || id >= J2_MAX_ID || j2_lock == NULL) {
		return NULL;
	}
	IOLockLock(j2_lock);
	s = j2_table[id];
	if (s != NULL) {
		s->retain();
	}
	IOLockUnlock(j2_lock);
	return s;
}

static J2Surface *
j2_alloc(void)
{
	j2_init_lock();
	J2Surface *s = OSTypeAlloc(J2Surface);
	if (s == NULL || !s->init()) {
		OSSafeReleaseNULL(s);
		return NULL;
	}
	s->state = IOBufferMemoryDescriptor::inTaskWithOptions(kernel_task, kIODirectionInOut, PAGE_SIZE, PAGE_SIZE);
	if (s->state == NULL) {
		s->release();
		return NULL;
	}
	bzero(s->state->getBytesNoCopy(), PAGE_SIZE);
	return s;
}

static bool
j2_publish(J2Surface *s)
{
	IOLockLock(j2_lock);
	bool ok = j2_insert_locked(s);
	IOLockUnlock(j2_lock);
	return ok;
}

static J2Surface *
j2_create_physical(uint64_t phys, uint32_t w, uint32_t h, uint32_t bpr)
{
	J2Surface *s = j2_alloc();
	if (s == NULL) {
		return NULL;
	}
	s->width = w;
	s->height = h;
	s->bytesPerRow = bpr;
	s->bytesPerElement = 4;
	s->elementWidth = s->elementHeight = 1;
	s->pixelFormat = J2_FMT_BGRA;
	s->allocSize = (uint32_t)round_page(bpr * h);
	s->memory = IOMemoryDescriptor::withPhysicalAddress((IOPhysicalAddress)phys, s->allocSize, kIODirectionInOut);
	s->mapCache = kIOMapWriteCombineCache;
	if (s->memory == NULL || !j2_publish(s)) {
		s->release();
		return NULL;
	}
	return s;
}

static uint32_t
j2_u32(OSDictionary *d, const char *key, uint32_t def)
{
	OSNumber *n = OSDynamicCast(OSNumber, d->getObject(key));
	return n != NULL ? n->unsigned32BitValue() : def;
}

static uint32_t j2_div_up(uint32_t a, uint32_t b) { return b > 1 ? (a + b - 1) / b : a; }

static uint32_t
j2_row_bytes(uint32_t width, uint32_t ew, uint32_t bpe)
{
	uint64_t row = (uint64_t)j2_div_up(width, ew) * bpe;
	return (uint32_t)((row + J2_ROW_ALIGN - 1) & ~(uint64_t)(J2_ROW_ALIGN - 1));
}

static IOReturn
j2_layout(J2Surface *s, OSDictionary *p)
{
	uint64_t end;
	s->width = j2_u32(p, "IOSurfaceWidth", 0);
	s->height = j2_u32(p, "IOSurfaceHeight", 0);
	s->bytesPerElement = (uint16_t)j2_u32(p, "IOSurfaceBytesPerElement", 4);
	s->elementWidth = (uint8_t)j2_u32(p, "IOSurfaceElementWidth", 1);
	s->elementHeight = (uint8_t)j2_u32(p, "IOSurfaceElementHeight", 1);
	s->pixelFormat = j2_u32(p, "IOSurfacePixelFormat", 0);
	s->cacheMode = j2_u32(p, "IOSurfaceCacheMode", 0);
	s->offset = j2_u32(p, "IOSurfaceOffset", 0);
	if (s->width > J2_MAX_DIM || s->height > J2_MAX_DIM || s->bytesPerElement > 64 || s->elementWidth == 0 || s->elementHeight == 0) {
		return kIOReturnBadArgument;
	}
	OSArray *planes = OSDynamicCast(OSArray, p->getObject("IOSurfacePlaneInfo"));
	/* patch 5400: SpringBoard meminta 420f/420v tanpa PlaneInfo dan bytesPerRow bidang Y (uji #33-#35: ditolak 0xe00002c2) */
	bool yuv = s->pixelFormat == 0x34323066 || s->pixelFormat == 0x34323076;
	if (yuv && p->getObject("IOSurfaceBytesPerElement") == NULL) {   /* #36: masih ditolak karena PlaneInfo ada dan bpe default 4 */
		s->bytesPerElement = 1;
		s->elementWidth = s->elementHeight = 1;
	}
	s->bytesPerRow = j2_u32(p, "IOSurfaceBytesPerRow", j2_row_bytes(s->width, s->elementWidth, s->bytesPerElement));
	if (s->bytesPerRow < (uint64_t)j2_div_up(s->width, s->elementWidth) * s->bytesPerElement) {
		return kIOReturnBadArgument;
	}
	end = (uint64_t)s->offset + (uint64_t)s->bytesPerRow * j2_div_up(s->height, s->elementHeight);
	s->planeCount = 0;
	yuv = yuv && (planes == NULL || planes->getCount() == 0);
	if (yuv) {
		struct j2_plane *y = &s->planes[0], *c = &s->planes[1];
		y->width = s->width;
		y->height = s->height;
		y->bytesPerElement = 1;
		c->width = j2_div_up(s->width, 2);
		c->height = j2_div_up(s->height, 2);
		c->bytesPerElement = 2;
		y->elementWidth = y->elementHeight = c->elementWidth = c->elementHeight = 1;
		y->bytesPerRow = s->bytesPerRow;
		c->bytesPerRow = s->bytesPerRow > c->width * 2 ? s->bytesPerRow : c->width * 2;
		y->offset = s->offset;
		y->size = y->bytesPerRow * y->height;
		c->offset = (uint32_t)round_page((uint64_t)y->offset + y->size);
		c->size = c->bytesPerRow * c->height;
		end = (uint64_t)c->offset + c->size;
		s->planeCount = 2;
	}
	if (planes != NULL) {
		uint64_t next = s->offset;
		if (planes->getCount() > J2_MAX_PLANES) {
			return kIOReturnBadArgument;
		}
		for (unsigned int i = 0; i < planes->getCount(); i++) {
			OSDictionary *pd = OSDynamicCast(OSDictionary, planes->getObject(i));
			struct j2_plane *pl = &s->planes[i];
			if (pd == NULL) {
				return kIOReturnBadArgument;
			}
			pl->width = j2_u32(pd, "IOSurfacePlaneWidth", s->width);
			pl->height = j2_u32(pd, "IOSurfacePlaneHeight", s->height);
			pl->bytesPerElement = (uint16_t)j2_u32(pd, "IOSurfacePlaneBytesPerElement", 1);
			pl->elementWidth = (uint8_t)j2_u32(pd, "IOSurfacePlaneElementWidth", 1);
			pl->elementHeight = (uint8_t)j2_u32(pd, "IOSurfacePlaneElementHeight", 1);
			if (pl->width > J2_MAX_DIM || pl->height > J2_MAX_DIM || pl->bytesPerElement > 64 || pl->elementWidth == 0 || pl->elementHeight == 0) {
				return kIOReturnBadArgument;
			}
			pl->bytesPerRow = j2_u32(pd, "IOSurfacePlaneBytesPerRow", j2_row_bytes(pl->width, pl->elementWidth, pl->bytesPerElement));
			pl->offset = j2_u32(pd, "IOSurfacePlaneOffset", (uint32_t)next);
			pl->size = j2_u32(pd, "IOSurfacePlaneSize", pl->bytesPerRow * j2_div_up(pl->height, pl->elementHeight));
			next = round_page((uint64_t)pl->offset + pl->size);
			if ((uint64_t)pl->offset + pl->size > end) {
				end = (uint64_t)pl->offset + pl->size;
			}
		}
		s->planeCount = planes->getCount();
	}
	uint64_t alloc = j2_u32(p, "IOSurfaceAllocSize", 0);
	if (alloc < end) {
		alloc = end;
	}
	alloc = round_page(alloc);
	if (alloc == 0 || alloc > J2_MAX_ALLOC) {
		return kIOReturnNoMemory;
	}
	s->allocSize = (uint32_t)alloc;
	return kIOReturnSuccess;
}

class J2SurfaceRef : public OSObject {
	OSDeclareDefaultStructors(J2SurfaceRef);

public:
	J2Surface *surface;
	IOMemoryMap *data;
	IOMemoryMap *state;
	uint32_t count;
	bool init() APPLE_KEXT_OVERRIDE { return OSObject::init(); }
	void free() APPLE_KEXT_OVERRIDE;
};
OSDefineMetaClassAndStructors(J2SurfaceRef, OSObject);

void
J2SurfaceRef::free()
{
	OSSafeReleaseNULL(data);
	OSSafeReleaseNULL(state);
	if (surface != NULL) {
		j2_put(surface);
		surface->release();
		surface = NULL;
	}
	OSObject::free();
}

class IOCoreSurfaceRoot : public IOService {
	OSDeclareDefaultStructors(IOCoreSurfaceRoot);

public:
	bool start(IOService *provider) APPLE_KEXT_OVERRIDE;
};
OSDefineMetaClassAndStructors(IOCoreSurfaceRoot, IOService);

bool
IOCoreSurfaceRoot::start(IOService *provider)
{
	if (!j2d_enabled() || !IOService::start(provider)) {
		return false;
	}
	j2_init_lock();
	setProperty(kIOUserClientClassKey, "IOSurfaceRootUserClient");
	registerService();
	printf("j2sf: IOCoreSurfaceRoot aktif\n");
	return true;
}

class IOSurfaceRootUserClient : public IOUserClient {
	OSDeclareDefaultStructors(IOSurfaceRootUserClient);

	task_t fTask;
	IOLock *fLock;
	OSArray *fRefs;
	uint64_t fSeen;

	J2SurfaceRef *findRef(uint32_t id, unsigned int *index);
	IOReturn addRef(J2Surface *s, J2SurfaceRef **refOut);
	IOReturn returnSurface(J2Surface *s, IOExternalMethodArguments *args);
	IOReturn create(IOExternalMethodArguments *args);
	IOReturn releaseId(uint32_t id);

public:
	bool initWithTask(task_t owningTask, void *securityID, UInt32 type) APPLE_KEXT_OVERRIDE;
	void free() APPLE_KEXT_OVERRIDE;
	IOReturn clientClose(void) APPLE_KEXT_OVERRIDE;
	IOReturn externalMethod(uint32_t selector, IOExternalMethodArguments *args, IOExternalMethodDispatch *dispatch,
	    OSObject *target, void *reference) APPLE_KEXT_OVERRIDE;
};
OSDefineMetaClassAndStructors(IOSurfaceRootUserClient, IOUserClient);

bool
IOSurfaceRootUserClient::initWithTask(task_t owningTask, void *securityID, UInt32 type)
{
	if (!IOUserClient::initWithTask(owningTask, securityID, type)) {
		return false;
	}
	fTask = owningTask;
	fLock = IOLockAlloc();
	fRefs = OSArray::withCapacity(16);
	return fLock != NULL && fRefs != NULL;
}

void
IOSurfaceRootUserClient::free()
{
	OSSafeReleaseNULL(fRefs);
	if (fLock != NULL) {
		IOLockFree(fLock);
		fLock = NULL;
	}
	IOUserClient::free();
}

IOReturn
IOSurfaceRootUserClient::clientClose(void)
{
	IOLockLock(fLock);
	fRefs->flushCollection();
	IOLockUnlock(fLock);
	terminate();
	return kIOReturnSuccess;
}

J2SurfaceRef *
IOSurfaceRootUserClient::findRef(uint32_t id, unsigned int *index)
{
	for (unsigned int i = 0; i < fRefs->getCount(); i++) {
		J2SurfaceRef *ref = (J2SurfaceRef *)fRefs->getObject(i);
		if (ref->surface->id == id) {
			if (index != NULL) {
				*index = i;
			}
			return ref;
		}
	}
	return NULL;
}

/* Hitung satu create/lookup lagi; petakan ke task pada kali pertama. Mengambil alih user count pemanggil atas s. */
IOReturn
IOSurfaceRootUserClient::addRef(J2Surface *s, J2SurfaceRef **refOut)
{
	IOLockLock(fLock);
	J2SurfaceRef *ref = findRef(s->id, NULL);
	if (ref != NULL && ref->surface == s) {
		ref->count++;
		IOLockUnlock(fLock);
		j2_put(s);
		*refOut = ref;
		return kIOReturnSuccess;
	}
	IOLockUnlock(fLock);
	ref = OSTypeAlloc(J2SurfaceRef);
	if (ref == NULL || !ref->init()) {
		OSSafeReleaseNULL(ref);
		j2_put(s);
		return kIOReturnNoMemory;
	}
	s->retain();
	ref->surface = s;
	ref->count = 1;
	ref->data = s->memory->createMappingInTask(fTask, 0, kIOMapAnywhere | s->mapCache);
	ref->state = s->state->createMappingInTask(fTask, 0, kIOMapAnywhere | kIOMapReadOnly);
	if (ref->data == NULL || ref->state == NULL) {
		printf("j2sf: createMappingInTask gagal (data=%p state=%p)\n", ref->data, ref->state);
		ref->release();
		return kIOReturnVMError;
	}
	IOLockLock(fLock);
	J2SurfaceRef *raced = findRef(s->id, NULL);
	if (raced != NULL && raced->surface == s) {
		raced->count++;
		IOLockUnlock(fLock);
		ref->release();
		*refOut = raced;
		return kIOReturnSuccess;
	}
	fRefs->setObject(ref);
	IOLockUnlock(fLock);
	ref->release();
	*refOut = ref;
	return kIOReturnSuccess;
}

static uint32_t
j2_result_len(J2Surface *s)
{
	return J2_HDR_SIZE + J2_PLANE_SIZE * (s->planeCount ? s->planeCount : 1);
}

static void
j2_fill_result(J2Surface *s, J2SurfaceRef *ref, uint8_t *out)
{
	bzero(out, J2_HDR_SIZE + J2_PLANE_SIZE * J2_MAX_PLANES);
	put64(out, 0x00, ref->data->getAddress());
	put64(out, 0x08, ref->state->getAddress());
	put64(out, 0x10, ref->state->getAddress() + 0x800);
	put32(out, 0x18, s->id);
	put32(out, 0x1c, s->allocSize);
	put32(out, 0x20, s->width);
	put32(out, 0x24, s->height);
	put32(out, 0x28, s->bytesPerRow);
	put32(out, 0x2c, s->offset);
	put32(out, 0x30, s->pixelFormat);
	put32(out, 0x34, s->allocSize);
	put32(out, 0x38, s->planeCount);
	memcpy(out + 0x40, &s->bytesPerElement, 2);
	out[0x42] = s->elementWidth;
	out[0x43] = s->elementHeight;
	put32(out, 0x44, s->cacheMode);
	for (uint32_t i = 0; i < s->planeCount; i++) {
		uint8_t *p = out + J2_HDR_SIZE + i * J2_PLANE_SIZE;
		const struct j2_plane *pl = &s->planes[i];
		put32(p, 0x00, pl->width);
		put32(p, 0x04, pl->height);
		put32(p, 0x0c, pl->offset);
		put32(p, 0x10, pl->bytesPerRow);
		put32(p, 0x14, pl->size);
		memcpy(p + 0x18, &pl->bytesPerElement, 2);
		p[0x1a] = pl->elementWidth;
		p[0x1b] = pl->elementHeight;
	}
}

static IOReturn
j2_struct_out(IOExternalMethodArguments *args, const void *buf, uint32_t len)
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

IOReturn
IOSurfaceRootUserClient::releaseId(uint32_t id)
{
	unsigned int index;
	IOLockLock(fLock);
	J2SurfaceRef *ref = findRef(id, &index);
	if (ref != NULL && --ref->count == 0) {
		fRefs->removeObject(index);
	}
	IOLockUnlock(fLock);
	return ref != NULL ? kIOReturnSuccess : kIOReturnNotFound;
}

/* Petakan s untuk klien ini dan jawab dgn hasil. Mengambil user count s. */
IOReturn
IOSurfaceRootUserClient::returnSurface(J2Surface *s, IOExternalMethodArguments *args)
{
	J2SurfaceRef *ref = NULL;
	IOReturn ret = addRef(s, &ref);
	if (ret != kIOReturnSuccess) {
		return ret;
	}
	uint32_t sz = J2_HDR_SIZE + J2_PLANE_SIZE * J2_MAX_PLANES;
	uint8_t *out = (uint8_t *)IOMalloc(sz);
	if (out == NULL) {
		ret = kIOReturnNoMemory;
	} else {
		j2_fill_result(s, ref, out);
		ret = j2_struct_out(args, out, j2_result_len(s));
		IOFree(out, sz);
	}
	if (ret != kIOReturnSuccess) {
		releaseId(s->id);
	}
	return ret;
}

IOReturn
IOSurfaceRootUserClient::create(IOExternalMethodArguments *args)
{
	const char *buf = (const char *)args->structureInput;
	uint32_t len = args->structureInputSize;
	char *copy = NULL;
	IOReturn ret;

	if (args->structureInputDescriptor != NULL) {
		len = (uint32_t)args->structureInputDescriptor->getLength();
		if (len == 0 || len > (64u << 10)) {
			return kIOReturnBadArgument;
		}
		copy = (char *)IOMalloc(len);
		if (copy == NULL) {
			return kIOReturnNoMemory;
		}
		args->structureInputDescriptor->readBytes(0, copy, len);
		buf = copy;
	}
	OSObject *obj = (buf != NULL && len > 0) ? OSUnserializeXML(buf, len) : NULL;
	if (copy != NULL) {
		IOFree(copy, len);
	}
	OSDictionary *props = OSDynamicCast(OSDictionary, obj);
	if (props == NULL) {
		OSSafeReleaseNULL(obj);
		printf("j2sf: create: kamus properti buruk (%u B)\n", len);
		return kIOReturnBadArgument;
	}
	J2Surface *s = j2_alloc();
	if (s == NULL) {
		props->release();
		return kIOReturnNoMemory;
	}
	ret = j2_layout(s, props);
	if (ret == kIOReturnSuccess) {
		IOBufferMemoryDescriptor *mem = NULL;
		uint32_t ringN = j2_ring_cfg();
		char pname[32];
		proc_selfname(pname, sizeof(pname));
		bool ring = ringN != 0 && s->allocSize >= J2_RING_MIN_SZ && strncmp(pname, "backboardd", 10) == 0;
		if (ring) {
			IOLockLock(j2_lock);
			uint32_t slot = j2_ring_n % ringN;
			IOBufferMemoryDescriptor *old = j2_ring[slot];
			s->seq = ++j2_ring_n;
			if (old != NULL && old->getLength() == s->allocSize) {
				old->retain();
				mem = old;
				s->aliased = true;
				j2_ring_alias++;
			}
			IOLockUnlock(j2_lock);
			if (mem == NULL) {
				mem = IOBufferMemoryDescriptor::inTaskWithOptions(kernel_task, kIODirectionInOut, s->allocSize, PAGE_SIZE);
				if (mem != NULL) {
					bzero(mem->getBytesNoCopy(), s->allocSize);
					mem->retain();
					IOLockLock(j2_lock);
					IOBufferMemoryDescriptor *prev = j2_ring[slot];
					j2_ring[slot] = mem;
					IOLockUnlock(j2_lock);
					OSSafeReleaseNULL(prev);
				}
			}
		} else if ((uint64_t)OSAddAtomic64(s->allocSize, (volatile SInt64 *)&j2_wired) + s->allocSize <= J2_WIRED_MAX) {
			mem = IOBufferMemoryDescriptor::inTaskWithOptions(kernel_task, kIODirectionInOut, s->allocSize, PAGE_SIZE);
		}
		if (mem == NULL) {
			if (!ring) {
				OSAddAtomic64(-(SInt64)s->allocSize, (volatile SInt64 *)&j2_wired);
			}
			ret = kIOReturnNoMemory;
		} else {
			if (!ring) {
				s->wired = true;
				bzero(mem->getBytesNoCopy(), s->allocSize);
			}
			s->memory = mem;
			s->mapCache = kIOMapDefaultCache;
			if (!j2_publish(s)) {
				ret = kIOReturnNoResources;
			}
		}
	}
	static uint32_t j2_stats_printed;
	if ((++j2_creates & 63) == 0 && j2_stats_printed++ < 24) {
		uint32_t live = 0;
		IOLockLock(j2_lock);
		for (uint32_t i = 1; i < J2_MAX_ID; i++) {
			if (j2_table[i] != NULL) {
				live++;
			}
		}
		IOLockUnlock(j2_lock);
		printf("j2sf: stat creates=%u live=%u wired=%lluKB rel_ok=%u rel_miss=%u sel1=%u sel4=%u sel5=%u sel20=%u sel21=%u sel33=%u sel34=%u ring=%u alias=%u oldswap=%u\n",
		    j2_creates, live, (unsigned long long)(j2_wired >> 10), j2_releases_ok, j2_releases_miss, j2_selcnt[1], j2_selcnt[4],
		    j2_selcnt[5], j2_selcnt[0x14], j2_selcnt[0x15], j2_selcnt[0x21], j2_selcnt[0x22], j2_ring_n, j2_ring_alias, j2_old_swaps);
	}
	static uint32_t logged, failed;
	if ((ret != kIOReturnSuccess && failed++ < 6) || (ret == kIOReturnSuccess && logged < 48)) {
		char name[32];
		proc_selfname(name, sizeof(name));
		logged++;
		printf("j2sf: %s create id %u %ux%u fmt 0x%x bpe %u bpr %u planes %u size %u kunci %u -> 0x%x\n", name, s->id,
		    s->width, s->height, s->pixelFormat, s->bytesPerElement, s->bytesPerRow, s->planeCount, s->allocSize,
		    props->getCount(), ret);
	}
	props->release();
	if (ret != kIOReturnSuccess) {
		s->release();
		return ret;
	}
	ret = returnSurface(s, args);
	s->release();
	return ret;
}

IOReturn
IOSurfaceRootUserClient::externalMethod(uint32_t selector, IOExternalMethodArguments *args,
    IOExternalMethodDispatch *dispatch, OSObject *target, void *reference)
{
	uint64_t arg0 = args->scalarInputCount > 0 ? args->scalarInput[0] : 0;
	IOReturn ret = kIOReturnSuccess;

	if (selector < 256) {
		OSIncrementAtomic((volatile SInt32 *)&j2_selcnt[selector]);
	}

	switch (selector) {
	case 0xd: {
		uint8_t limits[0x18] = { 0 };
		put32(limits, 0x0, J2_ROW_ALIGN - 1);
		put32(limits, 0x4, J2_ROW_ALIGN - 1);
		limits[0x16] = 1;
		ret = j2_struct_out(args, limits, sizeof(limits));
		break;
	}
	case 0:
		ret = create(args);
		break;
	case 1:
		ret = releaseId((uint32_t)arg0);
		if (ret == kIOReturnSuccess) {
			j2_releases_ok++;
		} else {
			j2_releases_miss++;
		}
		break;
	case 2:     /* lock: struct in {id, opsi, ?}; jawab dgn hasil terbaru */
	case 3: {   /* unlock */
		const uint32_t *in = (const uint32_t *)args->structureInput;
		uint32_t id = (in != NULL && args->structureInputSize >= 4) ? in[0] : 0;
		uint32_t opts = (in != NULL && args->structureInputSize >= 8) ? in[1] : 0;
		J2Surface *s = NULL;
		IOLockLock(fLock);
		J2SurfaceRef *ref = findRef(id, NULL);
		if (ref != NULL) {
			s = ref->surface;
			s->retain();
		}
		IOLockUnlock(fLock);
		if (s == NULL) {
			ret = kIOReturnNotFound;
			break;
		}
		if (selector == 3 && !(opts & 1)) {
			OSIncrementAtomic((volatile SInt32 *)j2_seed(s));
		}
		if (selector == 2 && args->structureOutputSize != 0) {
			IOLockLock(fLock);
			ref = findRef(id, NULL);
			if (ref != NULL) {
				uint32_t sz = J2_HDR_SIZE + J2_PLANE_SIZE * J2_MAX_PLANES;
				uint8_t *out = (uint8_t *)IOMalloc(sz);
				if (out != NULL) {
					j2_fill_result(s, ref, out);
					ret = j2_struct_out(args, out, j2_result_len(s));
					IOFree(out, sz);
				} else {
					ret = kIOReturnNoMemory;
				}
			}
			IOLockUnlock(fLock);
		}
		s->release();
		break;
	}
	case 0xe:   /* IncrementUseCount(id): halaman state +0x14 (IOSurfaceIsInUse membaca ini) */
	case 0xf: { /* DecrementUseCount(id) */
		IOLockLock(fLock);
		J2SurfaceRef *ref = findRef((uint32_t)arg0, NULL);
		if (ref != NULL) {
			volatile SInt32 *uc = (volatile SInt32 *)((uint8_t *)ref->surface->state->getBytesNoCopy() + 0x14);
			if (selector == 0xe) {
				OSIncrementAtomic(uc);
			} else if (*uc > 0) {
				OSDecrementAtomic(uc);
			}
		} else {
			ret = kIOReturnNotFound;
		}
		IOLockUnlock(fLock);
		break;
	}
	case 4: {
		J2Surface *s = j2_copy((uint32_t)arg0);
		ret = kIOReturnNotFound;
		if (s != NULL) {
			ret = j2_get(s) ? returnSurface(s, args) : kIOReturnNotFound;
			s->release();
		}
		break;
	}
	case 0x21: {
		OSObject *obj = NULL;
		ret = IOUserClient::copyObjectForPortNameInTask(fTask, (mach_port_name_t)arg0, &obj);
		J2Surface *s = OSDynamicCast(J2Surface, obj);
		if (ret == kIOReturnSuccess) {
			ret = (s != NULL && j2_get(s)) ? returnSurface(s, args) : kIOReturnBadArgument;
		}
		OSSafeReleaseNULL(obj);
		break;
	}
	case 0x22: {
		J2Surface *s = j2_copy((uint32_t)arg0);
		if (s == NULL || args->scalarOutputCount < 1) {
			OSSafeReleaseNULL(s);
			ret = kIOReturnNotFound;
			break;
		}
		mach_port_name_t name = 0;
		IOUserClient::copyPortNameForObjectInTask(fTask, s, &name);
		args->scalarOutput[0] = name;
		s->release();
		break;
	}
	default:
		for (uint32_t i = 0; i < args->scalarOutputCount; i++) {
			args->scalarOutput[i] = 0;
		}
		if (args->structureOutputDescriptor == NULL && args->structureOutput != NULL) {
			bzero(args->structureOutput, args->structureOutputSize);
		}
		break;
	}
	j2d_log_sel("j2sf", &fSeen, selector, args, ret);
	return ret;
}

/* ---------------- IOMobileFramebuffer ---------------- */

class IOMobileFramebuffer : public IOService {
	OSDeclareDefaultStructors(IOMobileFramebuffer);
};
OSDefineMetaClassAndStructors(IOMobileFramebuffer, IOService);

class IOMobileFramebufferUserClient;

class AppleCLCD : public IOMobileFramebuffer {
	OSDeclareDefaultStructors(AppleCLCD);

	IOWorkLoop *fWorkLoop;
	IOTimerEventSource *fVsync;
	uint64_t fVsyncCount;
	uint32_t fVsyncUS;      /* periode vsync palsu (boot-arg j2_vsync_hz, default 10) */
	static void vsyncFired(OSObject *owner, IOTimerEventSource *sender);

public:
	uint64_t fPhys;
	uint32_t fWidth, fHeight, fRowBytes, fSwapID;
	uintptr_t fPixels;
	J2Surface *fSurface;
	IOLock *fFLock;
	OSArray *fClients;
	bool fConsolePaused;
	uint64_t fSeen;

	bool start(IOService *provider) APPLE_KEXT_OVERRIDE;
	void addClient(IOMobileFramebufferUserClient *c);
	void removeClient(IOMobileFramebufferUserClient *c);
	void swap(const uint8_t *rec);
};
OSDefineMetaClassAndStructors(AppleCLCD, IOMobileFramebuffer);

#define J2_NOTIFY_TYPES 8
#define J2_NOTIFY_VSYNC 5

class IOMobileFramebufferUserClient : public IOUserClient {
	OSDeclareDefaultStructors(IOMobileFramebufferUserClient);

public:
	AppleCLCD *fFB;
	task_t fTask;
	mach_port_t fPort;
	io_user_reference_t fFunc[J2_NOTIFY_TYPES];
	io_user_reference_t fRefcon[J2_NOTIFY_TYPES];
	bool initWithTask(task_t owningTask, void *securityID, UInt32 type) APPLE_KEXT_OVERRIDE;
	bool start(IOService *provider) APPLE_KEXT_OVERRIDE;
	IOReturn clientClose(void) APPLE_KEXT_OVERRIDE;
	IOReturn registerNotificationPort(mach_port_t port, UInt32 type, io_user_reference_t refCon) APPLE_KEXT_OVERRIDE;
	IOReturn externalMethod(uint32_t selector, IOExternalMethodArguments *args, IOExternalMethodDispatch *dispatch,
	    OSObject *target, void *reference) APPLE_KEXT_OVERRIDE;
	void notify(uint32_t type, const uint64_t *values, uint32_t count);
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
	if (fPhys == 0 || fWidth == 0 || fHeight == 0 || fRowBytes < fWidth * 4) {
		printf("j2fb: tak ada framebuffer boot\n");
		return false;
	}
	fFLock = IOLockAlloc();
	fClients = OSArray::withCapacity(4);
	fSurface = j2_create_physical(fPhys, fWidth, fHeight, fRowBytes);
	fPixels = fSurface != NULL ? fSurface->kernelAddress() : 0;
	fWorkLoop = IOWorkLoop::workLoop();
	if (fFLock == NULL || fClients == NULL || fPixels == 0 || fWorkLoop == NULL) {
		printf("j2fb: persiapan gagal (lock=%p clients=%p pixels=%lx wl=%p)\n", fFLock, fClients, (unsigned long)fPixels, fWorkLoop);
		return false;
	}
	fVsync = IOTimerEventSource::timerEventSource(this, &AppleCLCD::vsyncFired);
	if (fVsync == NULL || fWorkLoop->addEventSource(fVsync) != kIOReturnSuccess) {
		printf("j2fb: tak ada timer vsync\n");
		return false;
	}
	{
		/* Di cpus=1, CoreAnimation menggambar tiap vsync; 60 Hz menghabiskan CPU yg dibutuhkan migrasi data (proyek sweet: 1+ jam).
		 * Dulu 10 Hz (masa migrasi data); kini 30 Hz agar sentuhan terasa. `j2_vsync_hz=N` (1..60) mengubahnya. */
		uint32_t hz = 30;
		if (PE_parse_boot_argn("j2_vsync_hz", &hz, sizeof(hz)) && (hz == 0 || hz > 60)) {
			hz = 30;
		}
		if (hz == 0) {
			hz = 30;
		}
		fVsyncUS = 1000000 / hz;
		printf("j2fb: vsync %u Hz (%u us)\n", hz, fVsyncUS);
	}
	fVsync->setTimeoutUS(fVsyncUS);
	setProperty(kIOUserClientClassKey, "IOMobileFramebufferUserClient");
	setProperty("external", false);
	registerService();
	printf("j2fb: AppleCLCD %ux%u pitch %u PA 0x%llx surface %u\n", fWidth, fHeight, fRowBytes, fPhys, fSurface->id);
	return true;
}

void
AppleCLCD::vsyncFired(OSObject *owner, IOTimerEventSource *sender)
{
	AppleCLCD *fb = (AppleCLCD *)owner;
	uint64_t now = mach_absolute_time();
	uint64_t count = ++fb->fVsyncCount;
	uint64_t v[6] = { (uint32_t)count, (uint32_t)(count >> 32), (uint32_t)now, (uint32_t)(now >> 32), 0, 0 };
	IOLockLock(fb->fFLock);
	for (unsigned int i = 0; i < fb->fClients->getCount(); i++) {
		((IOMobileFramebufferUserClient *)fb->fClients->getObject(i))->notify(J2_NOTIFY_VSYNC, v, 6);
	}
	IOLockUnlock(fb->fFLock);
	sender->setTimeoutUS(fb->fVsyncUS);
}

void
AppleCLCD::addClient(IOMobileFramebufferUserClient *c)
{
	IOLockLock(fFLock);
	fClients->setObject(c);
	IOLockUnlock(fFLock);
}

void
AppleCLCD::removeClient(IOMobileFramebufferUserClient *c)
{
	IOLockLock(fFLock);
	unsigned int i = fClients->getNextIndexOfObject(c, 0);
	if (i != (unsigned int)-1) {
		fClients->removeObject(i);
	}
	IOLockUnlock(fFLock);
}

static uint32_t j2_swaps_logged;
extern "C" { extern volatile uint32_t j2_swap_count; volatile uint32_t j2_swap_count;
	extern volatile uint64_t j2_copy_abs; volatile uint64_t j2_copy_abs;     /* J2Sensors.cpp: waktu menyalin piksel */
	extern volatile uint32_t j2_sb_ready; volatile uint32_t j2_sb_ready; }   /* dibaca J2Input.cpp (bangunkan layar) */
extern "C" void j2_sb_release(void);

void
AppleCLCD::swap(const uint8_t *rec)
{
	uint32_t mask = get32(rec, 0xc8);

	j2_swap_count++;
	if (!fConsolePaused) {
		uint32_t keep = 0;
		fConsolePaused = true;
		if (!(PE_parse_boot_argn("j2_fb_console", &keep, sizeof(keep)) && keep != 0)) {
			PE_Video video;
			PE_current_console(&video);
			PE_initialize_console(&video, kPEDisableScreen);
		}
	}
	for (uint32_t l = 0; l < J2_FB_LAYERS; l++) {
		uint32_t id = get32(rec, 0x44 + 4 * l);
		const uint8_t *a = rec + 0x50 + 16 * l;     /* src */
		const uint8_t *b = rec + 0x98 + 16 * l;     /* dst */
		int32_t sx = (int32_t)get32(a, 0), sy = (int32_t)get32(a, 4);
		int32_t dx = (int32_t)get32(b, 0), dy = (int32_t)get32(b, 4);
		int32_t w = (int32_t)get32(b, 8), h = (int32_t)get32(b, 12);

		if (!(mask & (1u << l)) || id == 0) {
			continue;
		}
		J2Surface *s = j2_copy(id);
		if (s != NULL && s->seq != 0 && j2_ring_size != 0 && j2_ring_n - s->seq >= j2_ring_size) {
			j2_old_swaps++;
		}
		if (j2_swaps_logged < 24) {
			j2_swaps_logged++;
			printf("j2fb: swap %u layer %u surf %u %ux%u fmt 0x%x bpr %u A %d,%d %u,%u B %d,%d %d,%d mask 0x%x\n",
			    get32(rec, 0x40), l, id, s ? s->width : 0, s ? s->height : 0, s ? s->pixelFormat : 0,
			    s ? s->bytesPerRow : 0, sx, sy, get32(a, 8), get32(a, 12), dx, dy, w, h, mask);
		}
		if (s == NULL || s == fSurface) {
			OSSafeReleaseNULL(s);
			continue;
		}
		uintptr_t src = s->kernelAddress();
		if (w <= 0 || h <= 0) {
			w = (int32_t)s->width;
			h = (int32_t)s->height;
		}
		if (sx < 0 || sy < 0) {
			sx = sy = 0;
		}
		if (dx < 0 || dy < 0) {
			dx = dy = 0;
		}
		if (w > (int32_t)s->width - sx) {
			w = (int32_t)s->width - sx;
		}
		if (h > (int32_t)s->height - sy) {
			h = (int32_t)s->height - sy;
		}
		if (w > (int32_t)fWidth - dx) {
			w = (int32_t)fWidth - dx;
		}
		if (h > (int32_t)fHeight - dy) {
			h = (int32_t)fHeight - dy;
		}
		uint64_t last = (uint64_t)s->offset + (uint64_t)(sy + h - 1) * s->bytesPerRow + (uint64_t)(sx + w) * 4;
		if (src != 0 && w > 0 && h > 0 && s->bytesPerElement == 4 && s->elementWidth == 1 && s->elementHeight == 1 &&
		    s->memory != NULL && last <= s->memory->getLength()) {
			uint64_t t0 = mach_absolute_time();
			for (int32_t y = 0; y < h; y++) {
				memcpy((void *)(fPixels + (uint64_t)(dy + y) * fRowBytes + (uint64_t)dx * 4),
				    (const void *)(src + s->offset + (uint64_t)(sy + y) * s->bytesPerRow + (uint64_t)sx * 4),
				    (size_t)w * 4);
			}
			j2_copy_abs += mach_absolute_time() - t0;
		}
		s->release();
	}
}

bool
IOMobileFramebufferUserClient::initWithTask(task_t owningTask, void *securityID, UInt32 type)
{
	char name[32];
	proc_selfname(name, sizeof(name));
	static uint32_t opens;                  /* keyboard membuka klien baru tiap ketukan (#38) */
	if (opens++ < 40) {
		printf("j2fb: %s membuka user client tipe %u\n", name, (unsigned)type);
	}
	if (strncmp(name, "SpringBoard", sizeof(name)) == 0) {
		j2_sb_ready++;
	}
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
	if (fFB == NULL || !IOUserClient::start(provider)) {
		return false;
	}
	fFB->addClient(this);
	return true;
}

IOReturn
IOMobileFramebufferUserClient::clientClose(void)
{
	if (fFB != NULL) {
		fFB->removeClient(this);
		IOLockLock(fFB->fFLock);
		mach_port_t old = fPort;
		fPort = MACH_PORT_NULL;
		IOLockUnlock(fFB->fFLock);
		if (old != MACH_PORT_NULL) {
			releaseNotificationPort(old);
		}
	}
	terminate();
	return kIOReturnSuccess;
}

IOReturn
IOMobileFramebufferUserClient::registerNotificationPort(mach_port_t port, UInt32 type, io_user_reference_t refCon)
{
	mach_port_t old;
	char name[32];
	proc_selfname(name, sizeof(name));
	static uint32_t ports;
	if (ports++ < 40) {
		printf("j2fb: %s registerNotificationPort tipe %u refcon 0x%llx\n", name, (unsigned)type, refCon);
	}
	IOLockLock(fFB->fFLock);
	old = fPort;
	fPort = port;
	IOLockUnlock(fFB->fFLock);
	if (old != MACH_PORT_NULL) {
		releaseNotificationPort(old);
	}
	return kIOReturnSuccess;
}

/* Dipanggil dgn kunci framebuffer dipegang. */
void
IOMobileFramebufferUserClient::notify(uint32_t type, const uint64_t *values, uint32_t count)
{
	OSAsyncReference64 ref;
	if (type >= J2_NOTIFY_TYPES || fFunc[type] == 0 || fPort == MACH_PORT_NULL) {
		return;
	}
	bzero(ref, sizeof(ref));
	setAsyncReference64(ref, fPort, (mach_vm_address_t)fFunc[type], fRefcon[type], fTask);   /* varian 5-arg menyalakan kIOUCAsync64Flag; varian 4-arg tidak -> pesan format 32-bit -> klien 64-bit lompat ke alamat terpotong */
	sendAsyncResult64WithOptions(ref, kIOReturnSuccess, (io_user_reference_t *)values, count, kIOUserNotifyOptionCanDrop);
}

IOReturn
IOMobileFramebufferUserClient::externalMethod(uint32_t selector, IOExternalMethodArguments *args,
    IOExternalMethodDispatch *dispatch, OSObject *target, void *reference)
{
	IOReturn ret = kIOReturnSuccess;
	uint64_t out[2] = { 0, 0 };
	uint32_t outCount = 0;

	switch (selector) {
	case 3: {   /* GetLayerDefaultSurface -> nama port IOSurface */
		mach_port_name_t name = 0;
		IOUserClient::copyPortNameForObjectInTask(fTask, fFB->fSurface, &name);
		out[0] = name;
		outCount = 1;
		break;
	}
	case 4:
		IOLockLock(fFB->fFLock);
		out[0] = ++fFB->fSwapID;
		IOLockUnlock(fFB->fFLock);
		outCount = 1;
		break;
	case 5: {
		uint8_t rec[J2_SWAP_SIZE];
		if (args->structureInputDescriptor != NULL || args->structureInput == NULL || args->structureInputSize < J2_SWAP_SIZE) {
			ret = kIOReturnBadArgument;
			break;
		}
		memcpy(rec, args->structureInput, sizeof(rec));
		fFB->swap(rec);
		break;
	}
	case 7:
		out[0] = 0;
		outCount = 1;
		break;
	case 0x12:  /* IsMainDisplay (iomfb_populate_display_infos: nilai 1 = layar utama) [observasi dyld cache] */
		out[0] = 1;
		outCount = 1;
		break;
	case 0x31:  /* SurfaceIsReplaceable(id) -> 1 = boleh dipakai ulang/ditimpa. `IOMFBDisplay::allocate_buffer` (QuartzCore) MELEWATI halaman yg dijawab 0
		     * dan membuat halaman+surface baru => kebocoran tak terbatas (akar uji #14/#15). Scanout kita menyalin piksel saat SwapEnd, jadi
		     * surface mana pun selalu aman ditimpa. [observasi: backtrace thr backboardd allocate_buffer -> _kern_SurfaceIsReplaceable] */
		out[0] = 1;
		outCount = 1;
		break;
	case 0x1c:  /* GetDotPitch (ppi) layar 540x960 5 inci */
		out[0] = 220;
		outCount = 1;
		break;
	case 8:
		out[0] = fFB->fWidth;
		out[1] = fFB->fHeight;
		outCount = 2;
		break;
	case 0x48:
		j2_sb_release();    /* patch 4100: backboardd sudah mengaktifkan notifikasi -> lepas SpringBoard yang dibekukan */
		if (args->scalarInputCount >= 3 && args->scalarInput[2] < J2_NOTIFY_TYPES) {
			uint32_t t = (uint32_t)args->scalarInput[2];
			IOLockLock(fFB->fFLock);
			fFunc[t] = args->scalarInput[0];
			fRefcon[t] = args->scalarInput[1];
			IOLockUnlock(fFB->fFLock);
		}
		break;
	case 0x4d:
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
#endif /* ARM64_BOARD_CONFIG_MT6737T */
