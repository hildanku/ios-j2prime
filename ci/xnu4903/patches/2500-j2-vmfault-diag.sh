#!/bin/bash
# Dijalankan dalam xnu/. DIAGNOSTIK (tanpa perubahan perilaku): bila vm_fault() pada abort user GAGAL, cetak pid, alamat, jenis akses, hasil
# dan entri vm_map di sekitar alamat (rentang, protection, max_protection, wired, submap) - maks 40 baris. Dibuat utk menyelidiki
# KERN_PROTECTION_FAILURE pada tulis ke halaman stack yang belum disentuh (sesi 6).
set -euo pipefail
python3 - <<'PY'
p = 'osfmk/arm64/sleh.c'
s = open(p).read()
anchor = '''		if (result == KERN_SUCCESS || result == KERN_ABORTED) {
			thread_exception_return();
			/* NOTREACHED */
		}

		codes[0] = result;
'''
assert s.count(anchor) == 1, 'jangkar handle_user_abort tidak unik'
new = '''		if (result == KERN_SUCCESS || result == KERN_ABORTED) {
			thread_exception_return();
			/* NOTREACHED */
		}
#if defined(ARM64_BOARD_CONFIG_MT6737T)
		{   /* j2-vmdiag */
			static int j2_vmdiag_n = 0;
			if (j2_vmdiag_n < 40) {
				vm_map_entry_t j2e = NULL;
				j2_vmdiag_n++;
				printf("j2vm: pid=%d addr=%#llx type=%#x res=%d esr=%#x fsc=%d\\n", task_pid(thread->task),
				    (unsigned long long)vm_fault_addr, (unsigned)fault_type, (int)result, (unsigned)esr, (int)fault_code);
				vm_map_lock_read(map);
				if (vm_map_lookup_entry(map, vm_fault_addr, &j2e)) {
					printf("j2vm:  in-entry %#llx-%#llx prot=%d max=%d wired=%d uw=%d sub=%d pmap=%d cow=%d\\n",
					    (unsigned long long)j2e->vme_start, (unsigned long long)j2e->vme_end, (int)j2e->protection,
					    (int)j2e->max_protection, (int)j2e->wired_count, (int)j2e->user_wired_count,
					    (int)j2e->is_sub_map, (int)j2e->use_pmap, (int)j2e->needs_copy);
				} else {
					printf("j2vm:  tidak ada entri; sebelumnya %#llx-%#llx\\n",
					    j2e ? (unsigned long long)j2e->vme_start : 0ULL, j2e ? (unsigned long long)j2e->vme_end : 0ULL);
				}
				vm_map_unlock_read(map);
			}
		}
#endif

		codes[0] = result;
'''
s = s.replace(anchor, new, 1)
inc = '#include <vm/vm_fault.h>\n'
assert s.count(inc) == 1
s = s.replace(inc, inc + '#include <vm/vm_map.h>\n#include <kern/task.h>\n', 1)
open(p, 'w').write(s)
PY
grep -n "j2-vmdiag" osfmk/arm64/sleh.c
