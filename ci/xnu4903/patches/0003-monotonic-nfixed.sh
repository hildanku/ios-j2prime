#!/bin/bash
# Konfigurasi BCM2837/MT6737T tidak menyalakan MONOTONIC (PMU Apple), tetapi machine/monotonic.h memakai
# MT_CORE_NFIXED tanpa syarat (dipakai bsd/sys/monotonic.h dari bsd_init.c). Beri nilai bawaan.
set -e
python3 - <<'PY'
p = 'osfmk/machine/monotonic.h'; s = open(p).read()
a = '#include <stdatomic.h>'
assert a in s
s = s.replace(a, '#ifndef MT_CORE_NFIXED\n#define MT_CORE_NFIXED 2\n#endif\n\n' + a, 1)
open(p, 'w').write(s)
PY
grep -n -B1 -A1 'MT_CORE_NFIXED 2' osfmk/machine/monotonic.h
