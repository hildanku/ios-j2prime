#!/bin/bash
# Dijalankan dalam xnu/. CONFIG_EMBEDDED melarang executable statis (tanpa MH_DYLDLINK) kecuali build DEVELOPMENT/DEBUG
# (mach_loader.c parse_machfile -> LOAD_FAILURE -> exec gagal 'namespace 9 (EXEC) code 1 BAD_MACHO'; diverifikasi lewat gdb:
# parse_machfile mengembalikan 4 sebelum load_segment/load_unixthread dipanggil, run 51873638910).
# Untuk bring-up kita izinkan binary uji statis; launchd/dyld sungguhan menggantikannya nanti.
set -euo pipefail
python3 - <<'PY'
p = 'bsd/kern/mach_loader.c'
s = open(p).read()
old = """#if !(DEVELOPMENT || DEBUG)
			return LOAD_FAILURE;
#endif"""
assert old in s, 'blok executable-statis tidak ditemukan'
if 'j2-allow-static' not in s:
    s = s.replace(old, """#if !(DEVELOPMENT || DEBUG) && !defined(ARM64_BOARD_CONFIG_MT6737T) /* j2-allow-static */
			return LOAD_FAILURE;
#endif""", 1)
    open(p, 'w').write(s)
PY
grep -n -B2 -A3 'j2-allow-static' bsd/kern/mach_loader.c
