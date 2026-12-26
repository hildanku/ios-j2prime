#!/bin/bash
# Dijalankan dalam xnu/. Tanpa kext AMFI (mpo_vnode_check_signature) tak ada yang menyalakan CS_VALID|CS_SIGNED pada cs_blob, sehingga proses tak pernah
# CS_SIGNED, cs_identity_get() mengembalikan NULL dan launchd gagal ("failed to get the code signing identity for a boot-task") [observasi gdb:
# csops(CS_OPS_IDENTITY) -> ENOENT; load_code_signature/ubc_cs_blob_add -> 0]. Untuk MT6737T, bila hook MAC tak menolak, cs_blob dianggap valid & signed.
# PELONGGARAN SENGAJA (bring-up): tanda tangan tidak diverifikasi oleh kebijakan apa pun; hash halaman tetap dicek saat page-in.
set -euo pipefail
python3 - <<'PY'
p = 'bsd/kern/ubc_subr.c'
s = open(p).read()
old = "error = mac_vnode_check_signature(vp, blob, imgp, &cs_flags, &signer_type, flags);\n"
assert s.count(old) == 2, 'jumlah panggilan mac_vnode_check_signature berubah: %d' % s.count(old)
new = old + """#if defined(ARM64_BOARD_CONFIG_MT6737T) /* j2-cs-valid */
	if (error == 0) {
		cs_flags |= CS_VALID | CS_SIGNED;
	}
#endif
"""
s = s.replace(old, new)
open(p, 'w').write(s)
PY
grep -c j2-cs-valid bsd/kern/ubc_subr.c
