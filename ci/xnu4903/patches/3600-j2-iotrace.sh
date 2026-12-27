#!/bin/bash
# Dijalankan dalam xnu/. Diagnostik IOKit: boot-arg j2_iotrace=1 mencetak (sekali per dict unik, maks 512) tiap pencarian layanan dari userland:
#   j2io[pid] svcs|svc n=<jumlah cocok> <dict XML terpotong>      (IOServiceGetMatchingServices / IOServiceGetMatchingService)
# dan tiap IOServiceOpen yg GAGAL: j2io[pid] open FAIL <kelas> type=<n> res=<kode>.
# Tujuan: daftar kelas IOKit yg diminta backboardd/SpringBoard/dll tetapi tak ada (n=0) = permukaan yg harus disediakan kernel (layar, HID, IOSurface, ...).
# Tanpa boot-arg: tak ada efek. Hanya MT6737T.
set -euo pipefail
python3 - <<'PY'
p = 'iokit/Kernel/IOUserClient.cpp'
s = open(p).read()
if 'j2-iotrace' not in s:
    inc = '#include <sys/proc.h>\n'
    assert s.count(inc) == 1
    s = s.replace(inc, inc + '#include <pexpert/pexpert.h>\n', 1)
    a = 'static kern_return_t\ninternal_io_service_get_matching_services(\n'
    assert s.count(a) == 1, 'jangkar matching_services'
    helper = r'''#if defined(ARM64_BOARD_CONFIG_MT6737T) /* j2-iotrace */
static int j2_iot_on = -1;
static void
j2_io_trace(OSDictionary * dict, const char * what, bool single)
{
	static uint32_t seen[512];
	static unsigned nseen;
	OSSerialize * ser;
	if (j2_iot_on < 0) {
		uint32_t v = 0;
		PE_parse_boot_argn("j2_iotrace", &v, sizeof(v));
		j2_iot_on = v ? 1 : 0;
	}
	if (!j2_iot_on || !dict) {
		return;
	}
	ser = OSSerialize::withCapacity(1024);
	if (!ser) {
		return;
	}
	if (dict->serialize(ser)) {
		const char * t = ser->text();
		uint32_t h = 2166136261u;
		unsigned i;
		bool dup = false;
		for (i = 0; t[i] && i < 400; i++) {
			h ^= (uint8_t)t[i];
			h *= 16777619u;
		}
		for (i = 0; i < nseen; i++) {
			if (seen[i] == h) {
				dup = true;
			}
		}
		if (!dup && nseen < 512) {
			unsigned n = 0;
			seen[nseen++] = h;
			if (single) {
				IOService * sv = IOService::copyMatchingService(dict);
				if (sv) {
					n = 1;
					sv->release();
				}
			} else {
				OSIterator * it = IOService::getMatchingServices(dict);
				if (it) {
					while (it->getNextObject()) {
						n++;
					}
					it->release();
				}
			}
			printf("j2io[%d] %s n=%u %.230s\n", proc_selfpid(), what, n, t);
		}
	}
	ser->release();
}
#endif

'''
    s = s.replace(a, helper + a, 1)
    b = '\t\t*existing = IOUserIterator::withIterator(IOService::getMatchingServices( dict ));\n'
    assert s.count(b) == 1, 'jangkar withIterator'
    s = s.replace(b, '#if defined(ARM64_BOARD_CONFIG_MT6737T)\n\t\tj2_io_trace(dict, "svcs", false);\n#endif\n' + b, 1)
    c = '\t\t*service = IOService::copyMatchingService( dict );\n\t\tkr = *service ? kIOReturnSuccess : kIOReturnNotFound;\n'
    assert s.count(c) == 1, 'jangkar copyMatchingService'
    s = s.replace(c, '#if defined(ARM64_BOARD_CONFIG_MT6737T)\n\t\tj2_io_trace(dict, "svc", true);\n#endif\n' + c, 1)
    d = '\t\tres = service->newUserClient( owningTask, (void *) owningTask,\n\t\t    connect_type, propertiesDict, &client );\n'
    assert s.count(d) == 1, 'jangkar newUserClient'
    s = s.replace(d, d + '#if defined(ARM64_BOARD_CONFIG_MT6737T) /* j2-iotrace */\n\t\tif (res != kIOReturnSuccess && j2_iot_on > 0) {\n\t\t\tprintf("j2io[%d] open FAIL %s type=%u res=%#x\\n", proc_selfpid(), service->getMetaClass()->getClassName(), (unsigned)connect_type, (unsigned)res);\n\t\t}\n#endif\n', 1)
    open(p, 'w').write(s)
PY
grep -c 'j2-iotrace\|j2_io_trace' iokit/Kernel/IOUserClient.cpp
