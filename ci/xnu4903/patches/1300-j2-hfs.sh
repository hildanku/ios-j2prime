#!/bin/bash
# Dijalankan dalam xnu/. Memasukkan HFS (apple-oss-distributions/hfs, tag hfs-407.1.3, APSL) sebagai bagian kernel (bsd/hfs/):
# xnu publik tidak punya filesystem (HFS/APFS ada di kext terpisah) sehingga root dari ramdisk tak bisa di-mount tanpa ini.
set -euo pipefail
FILES=$(cd "$(dirname "$0")/../files/hfs" && pwd)
HFS_TAG=hfs-407.1.3
[ -d ../hfs-src ] || git clone -q --depth 1 --branch "$HFS_TAG" https://github.com/apple-oss-distributions/hfs.git ../hfs-src
S=../hfs-src; D=bsd/hfs
rm -rf $D; mkdir -p $D/core $D/hfs_encodings
cp $S/core/*.c $S/core/*.h $D/core/
cp $S/hfs_encodings/hfs_encodings.c $S/hfs_encodings/hfs_encodings.h $S/hfs_encodings/hfs_encodinghint.c $D/hfs_encodings/
cp "$FILES/hfs_iokit.h" "$FILES/j2-hfs-config.h" "$FILES/j2_hfs_glue.c" $D/core/
for f in $D/core/*.c; do [ "$(basename $f)" = j2_hfs_glue.c ] || sed -i.bak '1i\
#include "j2-hfs-config.h"
' "$f"; done
for f in $D/hfs_encodings/*.c; do sed -i.bak '1i\
#include "../core/j2-hfs-config.h"
' "$f"; done
sed -i.bak 's/vp->v_type == VDIR/vnode_vtype(vp) == VDIR/' $D/core/hfs_search.c   # struct vnode opak di luar BSD_KERNEL_PRIVATE
find $D -name '*.bak' -delete
{ echo; echo "# HFS built-in (ios-j2prime patch 1300)"; for f in $D/core/*.c $D/hfs_encodings/*.c; do printf '%s\tstandard\n' "$f"; done; } >> bsd/conf/files
# daftarkan HFS tepat setelah vfsinit()
grep -q j2_hfs_register bsd/kern/bsd_init.c || sed -i.bak 's|^\tvfsinit();|\tvfsinit();\n#if defined(ARM64_BOARD_CONFIG_MT6737T)\n\t{ extern int j2_hfs_register(void); (void)j2_hfs_register(); }\n#endif|' bsd/kern/bsd_init.c
grep -n -B1 -A3 j2_hfs_register bsd/kern/bsd_init.c; tail -3 bsd/conf/files; ls $D/core | wc -l
