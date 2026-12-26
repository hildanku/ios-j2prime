#!/bin/bash
# Dijalankan dalam xnu/. launchd iOS 12 menolak boot task yang bukan "platform binary" (csops CS_OPS_STATUS & CS_PLATFORM_BINARY):
# `boot task is not a platform binary` [observasi QEMU]. Tanpa kext AMFI/trust cache tak ada binary yang berlabel platform.
# Untuk MT6737T semua proses dianggap platform binary. PELONGGARAN KEAMANAN SENGAJA (bring-up; seperti patch 1500/1600/1900).
set -euo pipefail
python3 - <<'PY'
p = 'bsd/kern/kern_cs.c'
s = open(p).read()
old = """	csblob = csproc_get_blob(p);

	/* If there is no csblob this returns 0 because
	 *  it is true that it is not a platform binary */
	return (csblob == NULL) ? 0 : csblob->csb_platform_binary;
"""
assert s.count(old) == 1, 'csproc_get_platform_binary berubah'
new = """#if defined(ARM64_BOARD_CONFIG_MT6737T) /* j2-platform-binary */
	(void)p;
	(void)csblob;
	return 1;
#else
	csblob = csproc_get_blob(p);

	/* If there is no csblob this returns 0 because
	 *  it is true that it is not a platform binary */
	return (csblob == NULL) ? 0 : csblob->csb_platform_binary;
#endif
"""
s = s.replace(old, new, 1)
open(p, 'w').write(s)
PY
grep -n -B3 -A8 j2-platform-binary bsd/kern/kern_cs.c
