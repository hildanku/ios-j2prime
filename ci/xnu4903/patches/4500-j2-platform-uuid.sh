#!/bin/bash
# Dijalankan dalam xnu/ (SETELAH 0200). Menerbitkan IOPlatformUUID dari /chosen (unique-chip-id + chip-id) dari J2PlatformExpert::start.
# xnu hanya menghitungnya di IOPlatformExpert::registerNVRAMController (tak pernah dipanggil di platform kita) => `gethostuuid` gagal =>
# CFPreferences kCFPreferencesCurrentHost (berkas ByHost) tak bisa ditulis => datamigrator tak bisa mencatat LastSystemVersion
# (proyek sweet, NOTES.md 'ROOT CAUSE of the endless migration: no IOPlatformUUID'). Algoritma sama dgn xnu (SHA1 namespace). Hanya MT6737T.
set -euo pipefail
python3 - <<'PY'
p = 'iokit/Kernel/IOPlatformExpert.cpp'
s = open(p).read()
if 'j2-platform-uuid' not in s:
    old = '\tpublishResource("IORTC", this);\n\tkprintf("J2PlatformExpert: start OK\\n");'
    assert s.count(old) == 1, 'jangkar J2PlatformExpert::start tidak unik/ada'
    new = r'''	publishResource("IORTC", this);
	{ /* j2-platform-uuid */
		IORegistryEntry * chosen = IORegistryEntry::fromPath("/chosen", gIODTPlane);
		if (chosen) {
			OSData * d1 = OSDynamicCast(OSData, chosen->getProperty("unique-chip-id"));
			OSData * d2 = OSDynamicCast(OSData, chosen->getProperty("chip-id"));
			if (d1 && d1->getLength() == 8 && d2 && d2->getLength() == 4) {
				SHA1_CTX context;
				uint8_t digest[SHA_DIGEST_LENGTH];
				uuid_string_t uuid;
				const uuid_t space = { 0xA6, 0xDD, 0x4C, 0xCB, 0xB5, 0xE8, 0x4A, 0xF5, 0xAC, 0xDD, 0xB6, 0xDC, 0x6A, 0x05, 0x42, 0xB8 };
				SHA1Init(&context);
				SHA1Update(&context, space, sizeof(space));
				SHA1Update(&context, d1->getBytesNoCopy(), d1->getLength());
				SHA1Update(&context, d2->getBytesNoCopy(), d2->getLength());
				SHA1Final(digest, &context);
				digest[6] = (digest[6] & 0x0F) | 0x50;
				digest[8] = (digest[8] & 0x3F) | 0x80;
				uuid_unparse(digest, uuid);
				OSString * str = OSString::withCString(uuid);
				if (str) {
					provider->setProperty(kIOPlatformUUIDKey, str);
					publishResource(kIOPlatformUUIDKey, str);
					kprintf("J2PlatformExpert: IOPlatformUUID %s\n", uuid);
					printf("j2: IOPlatformUUID %s\n", uuid);
					str->release();
				}
			} else {
				printf("j2: /chosen tanpa unique-chip-id/chip-id; IOPlatformUUID tak diterbitkan\n");
			}
			chosen->release();
		}
	}
	kprintf("J2PlatformExpert: start OK\n");'''
    s = s.replace(old, new, 1)
    open(p, 'w').write(s)
PY
grep -c j2-platform-uuid iokit/Kernel/IOPlatformExpert.cpp
