#!/bin/bash
# Dijalankan dalam xnu/ SETELAH 4700, 4800, 5000. Menambah iokit/Kernel/J2Sensors.cpp (suhu CPU, baterai s2mu005, pengaman uji) + personality.
set -euo pipefail
FILES="$(cd "$(dirname "$0")/../files" && pwd)"
{ echo '#pragma clang diagnostic ignored "-Weverything"'; cat "$FILES/J2Sensors.cpp"; } > iokit/Kernel/J2Sensors.cpp
grep -q J2Sensors.cpp iokit/conf/files || printf '\n# sensor J2 (ios-j2prime patch 5400)\niokit/Kernel/J2Sensors.cpp\t\toptional iokitcpp\n' >> iokit/conf/files
python3 - <<'PY'
p = 'iokit/KernelConfigTables.cpp'
s = open(p).read()
anchor = '    "   {"\n    "     \'IOClass\'         = IOPanicPlatform;"'
if 'J2Sensors' not in s:
    assert s.count(anchor) == 1, 'jangkar IOPanicPlatform tidak unik/ada'
    new = ('    "   {"\n    "     \'IOClass\'         = J2Sensors;"\n    "     \'IOProviderClass\' = IOResources;"\n'
           '    "     \'IOResourceMatch\' = IOKit;"\n    "     \'IOMatchCategory\' = J2Sensors;"\n    "   },"\n')
    open(p, 'w').write(s.replace(anchor, new + anchor, 1))
PY
grep -c J2Sensors iokit/KernelConfigTables.cpp
