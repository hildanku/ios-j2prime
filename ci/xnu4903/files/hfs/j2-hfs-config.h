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
#endif
