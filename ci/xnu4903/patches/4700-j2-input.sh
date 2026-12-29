#!/bin/bash
# Dijalankan dalam xnu/. Menambah lapis HID (IOHIDFamily-1090.270.6 + J2HID.cpp) dan driver tombol/sentuh J2Input.cpp,
# plus personality di KernelConfigTables.cpp. Aktif hanya dgn boot-arg j2_input=1. Hanya MT6737T.
set -euo pipefail
FILES="$(cd "$(dirname "$0")/../files" && pwd)"
mkdir -p iokit/Kernel/j2hid
cp "$FILES"/hid/* iokit/Kernel/j2hid/
cp "$FILES/J2Input.cpp" iokit/Kernel/J2Input.cpp
python3 - <<'PY'
# kernel ini tak punya AMFI, jadi backboardd tak bisa lolos cek entitlement: izinkan semua klien
p = 'iokit/Kernel/j2hid/IOHIDEventServiceUserClient.cpp'
s = open(p, encoding='latin-1').read()
a = s.index('    OSObject* entitlement = copyClientEntitlement(')
b = s.index('    result = super::init();', a)
s = s[:a] + s[b:]
open(p, 'w', encoding='latin-1').write(s)

# xnu dibangun dgn -Weverything -Werror; kode IOHIDFamily (dan driver ini) dikecualikan dari warning
for f in ('J2Input', 'j2hid/J2HID', 'j2hid/IOHIDEvent', 'j2hid/IOHIDEventServiceQueue', 'j2hid/IOHIDEventServiceUserClient'):
    p = 'iokit/Kernel/%s.cpp' % f
    s = open(p, encoding='latin-1').read()
    open(p, 'w', encoding='latin-1').write('#pragma clang diagnostic ignored "-Weverything"\n' + s)

p = 'iokit/conf/files'
s = open(p).read()
if 'J2Input.cpp' not in s:
    s += '\n# masukan J2 (ios-j2prime patch 4700)\n'
    for f in ('J2Input', 'j2hid/J2HID', 'j2hid/IOHIDEvent', 'j2hid/IOHIDEventServiceQueue', 'j2hid/IOHIDEventServiceUserClient'):
        s += 'iokit/Kernel/%s.cpp\t\toptional iokitcpp\n' % f
    open(p, 'w').write(s)

p = 'iokit/KernelConfigTables.cpp'
s = open(p).read()
anchor = '    "   {"\n    "     \'IOClass\'         = IOPanicPlatform;"'
if 'J2HIDButtons' not in s:
    assert s.count(anchor) == 1, 'jangkar IOPanicPlatform tidak unik/ada'
    new = ''
    for c in ('J2HIDButtons', 'J2HIDTouch', 'J2Input'):
        new += ('    "   {"\n    "     \'IOClass\'         = %s;"\n    "     \'IOProviderClass\' = IOResources;"\n'
                '    "     \'IOResourceMatch\' = IOKit;"\n    "     \'IOMatchCategory\' = %s;"\n    "   },"\n') % (c, c)
    s = s.replace(anchor, new + anchor, 1)
    open(p, 'w').write(s)
PY
grep -c J2HID iokit/KernelConfigTables.cpp
