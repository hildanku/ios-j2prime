#!/bin/bash
# Dijalankan dalam xnu/. launchd iOS 12 meminta identitas code signing boot task lewat csops(CS_OPS_IDENTITY) dan menolak bila gagal
# ("failed to get the code signing identity for a boot-task (fsck, /sbin/fsck)") [observasi QEMU]. Tanpa AMFI, p_csflags tak pernah
# CS_VALID sehingga csops mengembalikan EINVAL walau blob tanda tangan ada. Untuk MT6737T lewati cek CS_VALID/CS_DEBUGGED di jalur identity/teamid
# (identitas tetap diambil dari cs_blob bila ada; ENOENT bila tidak). PELONGGARAN SENGAJA (bring-up).
set -euo pipefail
python3 - <<'PY'
p = 'bsd/kern/kern_proc.c'
s = open(p).read()
old = """		proc_lock(pt);
		if ((pt->p_csflags & (CS_VALID | CS_DEBUGGED)) == 0) {
			proc_unlock(pt);
			error = EINVAL;
			break;
		}

		identity = ops == CS_OPS_TEAMID ?"""
assert s.count(old) == 1, 'jalur CS_OPS_IDENTITY berubah'
new = """		proc_lock(pt);
#if !defined(ARM64_BOARD_CONFIG_MT6737T) /* j2-csops-identity */
		if ((pt->p_csflags & (CS_VALID | CS_DEBUGGED)) == 0) {
			proc_unlock(pt);
			error = EINVAL;
			break;
		}
#endif

		identity = ops == CS_OPS_TEAMID ?"""
s = s.replace(old, new, 1)
open(p, 'w').write(s)
PY
grep -n -B2 -A8 j2-csops-identity bsd/kern/kern_proc.c
