#!/bin/bash
# Dijalankan dalam xnu/. Bring-up: tidak ada taskgated/AMFI, jadi binary tak bertanda tangan menempuh jalur upcall taskgated yang gagal
# (KERN_FAILURE -> SIGKILL "namespace 9 code 1" pada /sbin/launchd uji; observasi QEMU run 51871647395). Untuk MT6737T lewati upcall itu.
# SEMENTARA: ganti dengan penandatanganan ad-hoc sungguhan bila rootfs asli dipakai.
set -euo pipefail
python3 - <<'PY'
p = 'bsd/kern/kern_exec.c'
s = open(p).read()
marker = """	if (imgp->ip_csflags & CS_SIGNED) {
		error = 0;
		goto done;
	}

	/* The rest of the code is for signatures that either already have been externally"""
assert marker in s, 'marker check_for_signature tidak ditemukan'
if 'j2-no-taskgated' not in s:
    new = marker.replace("	/* The rest of the code", """#if defined(ARM64_BOARD_CONFIG_MT6737T)
	/* j2-no-taskgated: tanpa taskgated/AMFI di port ini; jangan bunuh proses tak bertanda tangan. */
	error = 0;
	goto done;
#endif

	/* The rest of the code""")
    s = s.replace(marker, new, 1)
    open(p, 'w').write(s)
PY
grep -n -B3 -A4 'j2-no-taskgated' bsd/kern/kern_exec.c
