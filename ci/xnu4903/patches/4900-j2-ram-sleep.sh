#!/bin/bash
# Dijalankan dalam xnu/. Hanya MT6737T.
#  (1) RAM sampai 0x9f000000 (sebelumnya 0x78000000): lubang 0x78000000-0x7fffffff (modem, consys, framebuffer 0x7fafe000) tetap ada di vm_pages
#      (array harus berurutan) tetapi tak pernah dilepas ke daftar bebas dan tidak pa_valid (jadi framebuffer tetap diperlakukan sbg non-RAM).
#      Ukuran RAM diberi loader (MEM_SIZE di phase4/m3/bootargs.h) dan ADT (mkadt_j2.py); dgn MEM_SIZE lama lubang tak tersentuh.
#      Halaman kernel dikunci 4 KB (xnu memakai 16 KB bila RAM > 1 GB).
#  (2) Sistem tak pernah tidur: uji HP #23 panic di IOPlatformExpert::sleepKernel (tak ada IOCPU).
set -euo pipefail
python3 - <<'PY'
def sub(p, pairs):
    s = open(p, encoding='latin-1').read()
    for a, b, n in pairs:
        assert s.count(a) == n, (p, s.count(a), a[:60])
        s = s.replace(a, b)
    open(p, 'w', encoding='latin-1').write(s)

sub('osfmk/arm/pmap.c', [(
'''#define pa_valid(x)                                                                     \\
	((x) >= vm_first_phys && (x) < vm_last_phys)''',
'''#if defined(ARM64_BOARD_CONFIG_MT6737T)
/* ios-j2prime patch 4900: lubang RAM modem/consys/framebuffer */
#define pa_valid(x)                                                                     \\
	((x) >= vm_first_phys && (x) < vm_last_phys && !((x) >= 0x78000000ULL && (x) < 0x80000000ULL))
#else
#define pa_valid(x)                                                                     \\
	((x) >= vm_first_phys && (x) < vm_last_phys)
#endif''', 1)])

# > 1 GB RAM membuat xnu memilih halaman 16 KB; eMMC/HFS/ADT kita diuji dgn 4 KB: kunci 4 KB
sub('osfmk/arm/arm_init.c', [('''			if (args->memSize > 1ULL * 1024 * 1024 * 1024) {''',
'''#if defined(ARM64_BOARD_CONFIG_MT6737T)
			if (0) {
#else
			if (args->memSize > 1ULL * 1024 * 1024 * 1024) {
#endif''', 1)])

sub('osfmk/vm/vm_resident.c', [
('''		if (vm_himemory_mode) {
			vm_page_release_startup(&vm_pages[i]);
		}
	}
	vm_page_pages''', '''		if (vm_himemory_mode && !J2_RAM_HOLE(phys_page)) {
			vm_page_release_startup(&vm_pages[i]);
		}
	}
	vm_page_pages''', 1),
('''		do {
			vm_page_release_startup(&vm_pages[--i]);
		} while (i != 0);''', '''		do {
			--i;
			if (!J2_RAM_HOLE(vm_first_phys_ppnum + i)) {
				vm_page_release_startup(&vm_pages[i]);
			}
		} while (i != 0);''', 1),
('''void
pmap_startup(
''', '''/* ios-j2prime patch 4900: 0x78000000-0x7fffffff bukan RAM milik kita (halaman 4 KiB) */
#if defined(ARM64_BOARD_CONFIG_MT6737T)
#define J2_RAM_HOLE(pn) ((pn) >= 0x78000 && (pn) < 0x80000)
#else
#define J2_RAM_HOLE(pn) (0)
#endif

void
pmap_startup(
''', 1),
])

sub('iokit/Kernel/IOPMrootDomain.cpp', [('''	int err = 0;

	// Conditions that prevent idle and demand system sleep.

	do {
''', '''	int err = 0;

	// Conditions that prevent idle and demand system sleep.

	do {
#if defined(ARM64_BOARD_CONFIG_MT6737T)
		err = 3;    // ios-j2prime patch 4900: port ini belum bisa tidur (tak ada IOCPU)
		break;
#endif
''', 1)])
PY
for f in osfmk/arm/arm_init.c osfmk/arm/pmap.c osfmk/vm/vm_resident.c iokit/Kernel/IOPMrootDomain.cpp; do
  grep -q 'pexpert/arm64/board_config.h' $f || python3 - "$f" <<'PY'
import sys, re
p = sys.argv[1]; s = open(p, encoding='latin-1').read()
i = s.index('#include'); s = s[:i] + '#if defined(__arm64__)\n#include <pexpert/arm64/board_config.h>\n#endif\n' + s[i:]
open(p, 'w', encoding='latin-1').write(s)
PY
done
