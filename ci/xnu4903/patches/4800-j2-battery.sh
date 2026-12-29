#!/bin/bash
# Dijalankan dalam xnu/. Menambah iokit/Kernel/J2Battery.cpp (baterai palsu 100%) + personality. Aktif hanya dgn boot-arg j2_battery=1.
set -euo pipefail
FILES="$(cd "$(dirname "$0")/../files" && pwd)"
{ echo '#pragma clang diagnostic ignored "-Weverything"'; cat "$FILES/J2Battery.cpp"; } > iokit/Kernel/J2Battery.cpp
grep -q J2Battery.cpp iokit/conf/files || printf '\n# baterai palsu J2 (ios-j2prime patch 4800)\niokit/Kernel/J2Battery.cpp\t\toptional iokitcpp\n' >> iokit/conf/files
python3 - <<'PY'
p = 'iokit/KernelConfigTables.cpp'
s = open(p).read()
anchor = '    "   {"\n    "     \'IOClass\'         = IOPanicPlatform;"'
if 'J2Battery' not in s:
    assert s.count(anchor) == 1, 'jangkar IOPanicPlatform tidak unik/ada'
    new = ('    "   {"\n    "     \'IOClass\'         = J2Battery;"\n    "     \'IOProviderClass\' = IOResources;"\n'
           '    "     \'IOResourceMatch\' = IOKit;"\n    "     \'IOMatchCategory\' = J2Battery;"\n    "   },"\n')
    open(p, 'w').write(s.replace(anchor, new + anchor, 1))
PY
grep -c J2Battery iokit/KernelConfigTables.cpp
