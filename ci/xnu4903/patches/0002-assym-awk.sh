#!/bin/bash
# assym.s: clang >= 15 cetak ".byte N" untuk nilai 1 karakter; ganti sed dengan awk (ci/xnu4903/assym.awk).
set -e
cp "$(dirname "$0")/../assym.awk" osfmk/conf/assym.awk
python3 - <<'PY'
import re
p = 'osfmk/conf/Makefile.template'; s = open(p).read()
n = re.sub(r"\t\$\(_v\)sed -e '/\^\[\[:space:\]\]\*DEFINITION__define__/!d;.*\n", "\t$(_v)awk -f $(SOURCE_DIR)/osfmk/conf/assym.awk genassym.o > $@\n", s)
assert n != s, 'aturan assym tidak ditemukan'
open(p, 'w').write(n)
PY
grep -n 'assym.awk' osfmk/conf/Makefile.template
