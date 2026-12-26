#!/bin/bash
# Dijalankan dalam xnu/. Driver blok virtio-blk (QEMU virt) tanpa IOKit: bsd/dev/j2_vblk.c, daftar setelah HFS, root lewat rd=vd0.
set -euo pipefail
FILES=$(cd "$(dirname "$0")/../files" && pwd)
cp "$FILES/j2_vblk.c" bsd/dev/j2_vblk.c
grep -q j2_vblk.c bsd/conf/files || printf '\n# virtio-blk (ios-j2prime patch 1700)\nbsd/dev/j2_vblk.c\tstandard\n' >> bsd/conf/files

# daftarkan perangkat segera setelah HFS (hanya aktif dengan boot-arg j2_vblk=1)
grep -q j2_vblk_register bsd/kern/bsd_init.c || python3 - <<'EOF'
p = 'bsd/kern/bsd_init.c'
s = open(p).read()
anchor = '\t{ extern int j2_hfs_register(void); (void)j2_hfs_register(); }\n#endif\n'
assert anchor in s, 'jangkar j2_hfs_register tidak ditemukan (patch 1300 harus jalan dulu)'
s = s.replace(anchor, anchor + '#if defined(ARM64_BOARD_CONFIG_MT6737T)\n\t{ extern int j2_vblk_register(void); (void)j2_vblk_register(); }\n#endif\n', 1)
open(p, 'w').write(s)
EOF

# IOFindBSDRoot: rd=vd0 -> perangkat blok virtio
grep -q j2_vblk_lookup iokit/bsddev/IOKitBSDInit.cpp || python3 - <<'EOF'
p = 'iokit/bsddev/IOKitBSDInit.cpp'
s = open(p).read()
anchor = '\tif ((!matching) && rdBootVar[0]) {\n\t\t// by BSD name\n'
assert s.count(anchor) == 1, 'jangkar IOFindBSDRoot tidak unik'
new = ('\tif (rdBootVar[0] == \'v\' && rdBootVar[1] == \'d\' && rdBootVar[2] == \'0\' && rdBootVar[3] == 0) {  /* j2-vblk */\n'
       '\t\textern dev_t j2_vblk_lookup(void);\n'
       '\t\tdev_t vdev = j2_vblk_lookup();\n'
       '\t\tif (vdev == (dev_t)-1) {\n'
       '\t\t\tpanic("IOFindBSDRoot: rd=vd0 tetapi perangkat virtio-blk belum terdaftar (boot-arg j2_vblk=1?)\\n");\n'
       '\t\t}\n'
       '\t\t*root = vdev;\n'
       '\t\trootName[0] = \'v\'; rootName[1] = \'d\'; rootName[2] = \'0\'; rootName[3] = 0;\n'
       '\t\tIOLog("BSD root: %s, major %d, minor %d\\n", rootName, major(*root), minor(*root));\n'
       '\t\t*oflags = 0;\n'
       '\t\tgoto iofrootx;\n'
       '\t}\n\n')
s = s.replace(anchor, new + anchor, 1)
open(p, 'w').write(s)
EOF
grep -n -B1 -A3 j2_vblk_register bsd/kern/bsd_init.c; grep -n "j2-vblk" iokit/bsddev/IOKitBSDInit.cpp
