#!/bin/bash
# Dijalankan dalam xnu/. Platform expert asli (AppleARMPE) memanggil registerService() di akhir start(); J2PlatformExpert tidak,
# sehingga IOSecureBSDRoot() (CONFIG_EMBEDDED) menunggu IOService::waitForMatchingService("IOPlatformExpert") 30 dtk lalu
# dereferensi NULL (assert hilang di RELEASE) -> data abort di bsd_init setelah mount root [observasi QEMU, run 51869795527].
set -euo pipefail
grep -q 'J2PlatformExpert: start OK' iokit/Kernel/IOPlatformExpert.cpp
grep -q 'j2-registerService' iokit/Kernel/IOPlatformExpert.cpp || sed -i.bak 's|^\(\t*\)kprintf("J2PlatformExpert: start OK\\n");|\1registerService();   /* j2-registerService */\n&|' iokit/Kernel/IOPlatformExpert.cpp
grep -n -B2 'J2PlatformExpert: start OK' iokit/Kernel/IOPlatformExpert.cpp
