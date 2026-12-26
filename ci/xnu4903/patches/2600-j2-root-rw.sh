#!/bin/bash
# Dijalankan dalam xnu/. UTANG "root read-only" (HANDOFF): RELEASE ARM = SECURE_KERNEL, dan di iOS asli root memang selalu ro
# (data ada di partisi /private/var terpisah). Di port ini seluruh iOS ada di SATU partisi (userdata), jadi root harus bisa rw.
# Dua penghalang di kernel [dibaca dari sumber xnu-4903, belum diuji di QEMU]:
#  1. bsd/vfs/vfs_syscalls.c (__mac_mount): "Release kernels are not allowed to mount "/" as rw" -> EPERM. Ini sumber
#     `mount() ... Operation not permitted` yang diamati dari `mount -uw /` (mount_hfs). Dimatikan untuk MT6737T.
#  2. bsd/vfs/vfs_subr.c (vfs_rootmountalloc_internal): root selalu dibuat MNT_RDONLY. Dengan boot-arg `j2_rootrw=1`
#     root langsung rw dari awal (tanpa bergantung pada `mount -uw /` userland). Tanpa boot-arg perilaku tak berubah.
# `GetMasterBlock: Error 16 (EBUSY) opening /dev/vd0` dari mount_hfs berasal dari spec_open (vfs_mountedon) dan sah di xnu asli.
# PELONGGARAN KEAMANAN SENGAJA, hanya MT6737T (ios-j2prime). Jangan aktifkan di HP sebelum driver eMMC tulis teruji.
set -euo pipefail
python3 - <<'PY'
p = 'bsd/vfs/vfs_syscalls.c'
s = open(p).read()
old = '#if SECURE_KERNEL\n\t\tif ((flags & MNT_RDONLY) == 0) {\n\t\t\t/* Release kernels are not allowed to mount "/" as rw */'
if 'j2-root-rw' not in s:
    assert s.count(old) == 1, 'blok EPERM root-rw tidak unik/ada'
    new = '#if SECURE_KERNEL && !defined(ARM64_BOARD_CONFIG_MT6737T) /* j2-root-rw */\n\t\tif ((flags & MNT_RDONLY) == 0) {\n\t\t\t/* Release kernels are not allowed to mount "/" as rw */'
    s = s.replace(old, new, 1)
    open(p, 'w').write(s)

p = 'bsd/vfs/vfs_subr.c'
s = open(p).read()
old = '\tmp->mnt_flag = MNT_RDONLY | MNT_ROOTFS;\n'
if 'j2-root-rw' not in s:
    assert s.count(old) == 1, 'jangkar mnt_flag root tidak unik/ada'
    new = ('#if defined(ARM64_BOARD_CONFIG_MT6737T) /* j2-root-rw */\n'
           '\t{\n'
           '\t\tuint32_t j2_rootrw = 0;\n'
           '\t\tmp->mnt_flag = MNT_ROOTFS;\n'
           '\t\tif (!(PE_parse_boot_argn("j2_rootrw", &j2_rootrw, sizeof(j2_rootrw)) && j2_rootrw)) {\n'
           '\t\t\tmp->mnt_flag |= MNT_RDONLY;\n'
           '\t\t} else {\n'
           '\t\t\tprintf("j2: root dipasang rw (boot-arg j2_rootrw)\\n");\n'
           '\t\t}\n'
           '\t}\n'
           '#else\n' + old + '#endif\n')
    s = s.replace(old, new, 1)
    inc = '#include <sys/param.h>\n'
    assert s.count(inc) >= 1, 'jangkar include tidak ada'
    s = s.replace(inc, inc + '#include <pexpert/pexpert.h> /* j2-root-rw: PE_parse_boot_argn */\n', 1)
    open(p, 'w').write(s)
PY
grep -n -B1 -A3 'j2-root-rw' bsd/vfs/vfs_syscalls.c bsd/vfs/vfs_subr.c
