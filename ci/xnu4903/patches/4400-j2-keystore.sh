#!/bin/bash
# Dijalankan dalam xnu/. Menambah iokit/Kernel/J2KeyStore.cpp (AppleKeyStore + user client, tanpa SEP) + personality di KernelConfigTables.cpp
# (cocok pada IOResources). Aktif hanya dgn boot-arg j2_keystore=1. Lihat J2KeyStore.cpp.
set -euo pipefail
FILES="$(cd "$(dirname "$0")/../files" && pwd)"
cp "$FILES/J2KeyStore.cpp" iokit/Kernel/J2KeyStore.cpp
grep -q J2KeyStore.cpp iokit/conf/files || printf '\n# AppleKeyStore J2 (ios-j2prime patch 4400)\niokit/Kernel/J2KeyStore.cpp\t\toptional iokitcpp\n' >> iokit/conf/files
python3 - <<'PY'
p = 'iokit/KernelConfigTables.cpp'
s = open(p).read()
anchor = '    "   {"\n    "     \'IOClass\'         = IOPanicPlatform;"'
if 'AppleKeyStore' not in s:
    assert s.count(anchor) == 1, 'jangkar IOPanicPlatform tidak unik/ada'
    new = ('    "   {"\n    "     \'IOClass\'         = AppleKeyStore;"\n    "     \'IOProviderClass\' = IOResources;"\n'
           '    "     \'IOResourceMatch\' = IOKit;"\n    "     \'IOMatchCategory\' = AppleKeyStore;"\n    "   },"\n')
    s = s.replace(anchor, new + anchor, 1)
    open(p, 'w').write(s)
PY
grep -c AppleKeyStore iokit/KernelConfigTables.cpp
