// boot_args xnu-4903 (pexpert/arm64/boot.h, revisi 2). Dipakai loader (tulis) dan kernel uji (baca).
#ifndef BOOTARGS_H
#define BOOTARGS_H
typedef unsigned short u16; typedef unsigned long long u64;
typedef struct { u64 v_baseAddr, v_display, v_rowBytes, v_width, v_height, v_depth; } Boot_Video;
typedef struct {
	u16 Revision, Version;
	u64 virtBase, physBase, memSize, topOfKernelData;
	Boot_Video Video;
	u32 machineType;
	u64 deviceTreeP;		/* void* di 64-bit: ALAMAT VIRTUAL kernel (virtBase + pa - physBase) */
	u32 deviceTreeLength;
	char CommandLine[256];
	u64 bootFlags, memSizeActual;
} boot_args;
_Static_assert(__builtin_offsetof(boot_args, virtBase) == 8, "virtBase");
_Static_assert(__builtin_offsetof(boot_args, Video) == 40, "Video");
_Static_assert(__builtin_offsetof(boot_args, machineType) == 88, "machineType");
_Static_assert(__builtin_offsetof(boot_args, deviceTreeP) == 96, "deviceTreeP");
_Static_assert(__builtin_offsetof(boot_args, CommandLine) == 108, "CommandLine");
_Static_assert(__builtin_offsetof(boot_args, bootFlags) == 368, "bootFlags");
_Static_assert(sizeof(boot_args) == 384, "sizeof");

// Tata letak fisik (SEMENTARA, ditetapkan ulang di M5 dari segmen Mach-O kernel asli).
#define PHYS_BASE   0x44000000ull
#define MEM_SIZE    0x5b000000ull		/* sampai 0x9effffff; lubang 0x78000000-0x7fffffff ditangani patch kernel 4900 (WAJIB kernel >= 4900) */
#define VIRT_BASE   0xfffffff007000000ull	/* VA dari PHYS_BASE; teks kernel di +0x4000 = 0xfffffff007004000 */
#define KERN_LOAD   0x44004000ull
#define ADT_LOAD    0x46000000ull
#define BOOTARGS_PA 0x46100000ull
#define TOP_KDATA   0x46104000ull
#define CMDLINE     "-v debug=0x14e cpus=4 serial=0 rd=vd0 j2_emmc=1 j2_emmc_off=7643136 j2_emmc_len=7588920 j2_emmc_rw=1 j2_rootrw=1 j2_halt=1800 j2_wdt=1860 j2_noswap=1 j2_exittrace=1 j2_display=1 j2_vsync_hz=60 j2_keystore=1 j2_input=1 j2_battery=1 enable-hactivation-ma=1"
#endif
