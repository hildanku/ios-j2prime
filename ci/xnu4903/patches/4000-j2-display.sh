#!/bin/bash
# Dijalankan dalam xnu/. Menambah iokit/Kernel/J2Display.cpp (IOMobileFramebuffer/AppleCLCD + IOCoreSurfaceRoot tahap A)
# dan dua personality di KernelConfigTables.cpp (cocok pada IOResources). Aktif hanya dgn boot-arg j2_display=1.
set -euo pipefail
FILES="$(cd "$(dirname "$0")/../files" && pwd)"
cp "$FILES/J2Display.cpp" iokit/Kernel/J2Display.cpp
grep -q J2Display.cpp iokit/conf/files || printf '\n# layar J2 (ios-j2prime patch 4000)\niokit/Kernel/J2Display.cpp\t\toptional iokitcpp\n' >> iokit/conf/files
python3 - <<'PY'
p = 'iokit/KernelConfigTables.cpp'
s = open(p).read()
anchor = '    "   {"\n    "     \'IOClass\'         = IOPanicPlatform;"'
if 'AppleCLCD' not in s:
    assert s.count(anchor) == 1, 'jangkar IOPanicPlatform tidak unik/ada'
    new = ('    "   {"\n    "     \'IOClass\'         = IOCoreSurfaceRoot;"\n    "     \'IOProviderClass\' = IOResources;"\n'
           '    "     \'IOResourceMatch\' = IOKit;"\n    "     \'IOMatchCategory\' = IOCoreSurfaceRoot;"\n    "   },"\n'
           '    "   {"\n    "     \'IOClass\'         = AppleCLCD;"\n    "     \'IOProviderClass\' = IOResources;"\n'
           '    "     \'IOResourceMatch\' = IOKit;"\n    "     \'IOMatchCategory\' = AppleCLCD;"\n    "   },"\n')
    s = s.replace(anchor, new + anchor, 1)
    open(p, 'w').write(s)
PY
grep -n -B1 -A6 'AppleCLCD' iokit/KernelConfigTables.cpp | head -20
