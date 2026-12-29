#!/bin/bash
# Dijalankan dalam xnu/. Menambah iokit/Kernel/J2DiagData.cpp (AppleDiagnosticDataAccessReadOnly kosong) + personality di KernelConfigTables.cpp
# (cocok pada IOResources). Lihat J2DiagData.cpp.
set -euo pipefail
FILES="$(cd "$(dirname "$0")/../files" && pwd)"
cp "$FILES/J2DiagData.cpp" iokit/Kernel/J2DiagData.cpp
grep -q J2DiagData.cpp iokit/conf/files || printf '\n# AppleDiagnosticDataAccessReadOnly J2 (ios-j2prime patch 4600)\niokit/Kernel/J2DiagData.cpp\t\toptional iokitcpp\n' >> iokit/conf/files
python3 - <<'PY'
p = 'iokit/KernelConfigTables.cpp'
s = open(p).read()
anchor = '    "   {"\n    "     \'IOClass\'         = IOPanicPlatform;"'
if 'AppleDiagnosticDataAccessReadOnly' not in s:
    assert s.count(anchor) == 1, 'jangkar IOPanicPlatform tidak unik/ada'
    new = ('    "   {"\n    "     \'IOClass\'         = AppleDiagnosticDataAccessReadOnly;"\n    "     \'IOProviderClass\' = IOResources;"\n'
           '    "     \'IOResourceMatch\' = IOKit;"\n    "     \'IOMatchCategory\' = AppleDiagnosticDataAccessReadOnly;"\n    "   },"\n')
    s = s.replace(anchor, new + anchor, 1)
    open(p, 'w').write(s)
PY
grep -c AppleDiagnosticDataAccessReadOnly iokit/KernelConfigTables.cpp
