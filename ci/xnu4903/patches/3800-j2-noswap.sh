#!/bin/bash
# Dijalankan dalam xnu/. Boot-arg `j2_noswap=1` mematikan pembuatan swapfile (vm_num_swap_files_config=0).
# Alasan [observasi QEMU 2026-12-28]: /private/var/vm/swapfile0 = 128 MiB dibuat dalam 2 menit pertama boot dan
# menghabiskan sebagian besar slack root (partisi userdata terbatas; dugaan: ikut memicu 'No space left on device').
# Kompresor memori tetap jalan tanpa swap (VM_PAGER_COMPRESSOR_NO_SWAP-ish: put gagal -> segmen tetap di RAM terkompresi).
# Tanpa boot-arg perilaku tak berubah.
set -euo pipefail
python3 - <<'PY'
p = 'osfmk/vm/vm_compressor_backing_store.c'
s = open(p).read()
old = '\tvm_num_swap_files_config = VM_MAX_SWAP_FILE_NUM;\n\n\tprintf("VM Swap Subsystem is ON\\n");\n'
if 'j2-noswap' not in s:
    assert s.count(old) == 1, 'jangkar vm_swap_init tidak unik/ada'
    new = ('\tvm_num_swap_files_config = VM_MAX_SWAP_FILE_NUM;\n'
           '#if defined(ARM64_BOARD_CONFIG_MT6737T) /* j2-noswap */\n'
           '\t{\n'
           '\t\tuint32_t j2_noswap = 0;\n'
           '\t\tif (PE_parse_boot_argn("j2_noswap", &j2_noswap, sizeof(j2_noswap)) && j2_noswap) {\n'
           '\t\t\tvm_num_swap_files_config = 0;\n'
           '\t\t\tprintf("j2: swapfile dimatikan (boot-arg j2_noswap)\\n");\n'
           '\t\t}\n'
           '\t}\n'
           '#endif\n\n\tprintf("VM Swap Subsystem is ON\\n");\n')
    s = s.replace(old, new, 1)
    if 'pexpert/pexpert.h' not in s:
        inc = '#include <vm/vm_pageout.h>\n'
        assert inc in s, 'jangkar include tidak ada'
        s = s.replace(inc, inc + '#include <pexpert/pexpert.h> /* j2-noswap */\n', 1)
    open(p, 'w').write(s)
PY
grep -n -A4 'j2-noswap' osfmk/vm/vm_compressor_backing_store.c
