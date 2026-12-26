#!/bin/bash
# Dijalankan dalam xnu/. Bring-up tanpa AMFI/taskgated/tanda tangan kode: build RELEASE ARM memakai cabang SECURE_KERNEL di kern_cs.c
# (cs_*_enforcement_enable = const 1, tak bisa dimatikan lewat boot-arg; simbol cs_enforcement_panic tak ada di kernel [observasi]).
# parse_machfile gagal (LOAD_FAILURE, !got_code_signatures && cs_process_global_enforcement()) untuk /sbin/launchd uji [observasi gdb, run 51875460939].
# Untuk MT6737T matikan enforcement. SEMENTARA: ganti dengan penandatanganan ad-hoc + AMFI-stub bila ingin enforcement.
set -euo pipefail
python3 - <<'PY'
p = 'bsd/kern/kern_cs.c'
s = open(p).read()
old = """const int cs_system_enforcement_enable = 1;
const int cs_process_enforcement_enable = 1;
const int cs_library_val_enable = 1;
"""
assert old in s, 'blok SECURE_KERNEL tidak ditemukan'
if 'j2-no-cs' not in s:
    new = """#if defined(ARM64_BOARD_CONFIG_MT6737T) /* j2-no-cs */
const int cs_system_enforcement_enable = 0;
const int cs_process_enforcement_enable = 0;
const int cs_library_val_enable = 0;
#else
""" + old + "#endif\n"
    s = s.replace(old, new, 1)
    open(p, 'w').write(s)
PY
grep -n -B1 -A8 'j2-no-cs' bsd/kern/kern_cs.c
