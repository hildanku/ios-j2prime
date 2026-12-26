/* Konfigurasi HFS bawaan (menggantikan kext-config.h Apple) untuk HFS yang dikompilasi masuk ke kernel ios-j2prime.
 * Dimasukkan di baris pertama setiap berkas HFS oleh patch 1300. */
#ifndef J2_HFS_CONFIG_H
#define J2_HFS_CONFIG_H
#undef CONFIG_PROTECT            /* tanpa AppleKeyStore: content protection nonaktif untuk HFS */
#ifndef HFS_COMPRESSION
#define HFS_COMPRESSION 1
#endif
#ifndef FIFO
#define FIFO 1
#endif
#ifndef NAMEDSTREAMS
#define NAMEDSTREAMS 1
#endif
#ifndef CONFIG_HFS_DIRLINK
#define CONFIG_HFS_DIRLINK 1
#endif
#ifndef CONFIG_SEARCHFS
#define CONFIG_SEARCHFS 1
#endif
/* KPI kext -> simbol internal kernel (di dalam kernel versi KPI tersembunyi) */
#define ubc_create_upl(vp, off, sz, upl, pl, fl) ubc_create_upl_kernel((vp), (off), (sz), (upl), (pl), (fl), VM_KERN_MEMORY_FILE)
#define sysctlbyname kernel_sysctlbyname
#ifdef __cplusplus
extern "C"
#endif
int kernel_sysctlbyname(const char *name, void *oldp, unsigned long *oldlenp, void *newp, unsigned long newlen);
#endif
