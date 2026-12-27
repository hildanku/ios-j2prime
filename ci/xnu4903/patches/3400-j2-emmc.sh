#!/bin/bash
# Dijalankan dalam xnu/. Driver blok eMMC BACA-SAJA untuk MT6737T (MSDC0 PIO, CMD17): bsd/dev/j2_emmc.c, node devfs vd0/rvd0,
# aktif HANYA dgn boot-arg j2_emmc=1 + j2_emmc_off=<sektor> + j2_emmc_len=<sektor> (gagal tertutup). Root lewat rd=vd0 (fallback
# ke j2_emmc_lookup bila virtio-blk tak terdaftar). Butuh patch 1700 (j2_vblk, titik sisip register + cabang rd=vd0). Tak bisa diuji di QEMU.
set -euo pipefail
FILES=$(cd "$(dirname "$0")/../files" && pwd)
cp "$FILES/j2_emmc.c" bsd/dev/j2_emmc.c
grep -q j2_emmc.c bsd/conf/files || printf '\n# eMMC MSDC0 baca-saja (ios-j2prime patch 3400)\nbsd/dev/j2_emmc.c\tstandard\n' >> bsd/conf/files

python3 - <<'PY'
p = 'bsd/kern/bsd_init.c'
s = open(p).read()
if 'j2_emmc_register' not in s:
    anchor = '\t{ extern int j2_vblk_register(void); (void)j2_vblk_register(); }\n#endif\n'
    assert s.count(anchor) == 1, 'jangkar j2_vblk_register tidak ditemukan (patch 1700 harus jalan dulu)'
    s = s.replace(anchor, anchor + '#if defined(ARM64_BOARD_CONFIG_MT6737T)\n\t{ extern int j2_emmc_register(void); (void)j2_emmc_register(); }\n#endif\n', 1)
    open(p, 'w').write(s)
p = 'iokit/bsddev/IOKitBSDInit.cpp'
s = open(p).read()
if 'j2_emmc_lookup' not in s:
    anchor = '\t\tdev_t vdev = j2_vblk_lookup();\n'
    assert s.count(anchor) == 1, 'jangkar j2_vblk_lookup tidak ditemukan (patch 1700 harus jalan dulu)'
    new = anchor + ('\t\tif (vdev == (dev_t)-1) {  /* j2-emmc */\n'
                    '\t\t\textern dev_t j2_emmc_lookup(void);\n'
                    '\t\t\tvdev = j2_emmc_lookup();\n'
                    '\t\t}\n')
    s = s.replace(anchor, new, 1)
    open(p, 'w').write(s)
PY
grep -n 'j2_emmc' bsd/kern/bsd_init.c iokit/bsddev/IOKitBSDInit.cpp bsd/conf/files
