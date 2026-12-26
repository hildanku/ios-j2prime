#!/bin/bash
# Dijalankan dalam xnu/. Memasukkan bagian kernel libpthread (apple-oss-distributions/libpthread, tag libpthread-330.250.2, APSL)
# ke kernel: bsd/pthread/lp/. Di xnu publik pthread_functions diisi oleh pthread.kext; kita daftarkan langsung dari pthread_init().
# Menggantikan tabel stub patch 1100 (tabel stub tak lagi dipakai).
set -euo pipefail
TAG=libpthread-330.250.2
[ -d ../libpthread-src ] || git clone -q --depth 1 --branch "$TAG" https://github.com/apple-oss-distributions/libpthread.git ../libpthread-src
S=../libpthread-src/kern; D=bsd/pthread/lp
rm -rf $D; mkdir -p $D
cp $S/*.h $D/
cp ../libpthread-src/private/qos_private.h $D/qos_private.h
# <sys/qos.h> dan <sys/qos_private.h> tidak ada di pohon xnu (milik libpthread/SDK): pasang ke bsd/sys/
sed '/#include <Availability.h>/d' ../libpthread-src/sys/qos.h > bsd/sys/qos.h
cp ../libpthread-src/sys/qos_private.h bsd/sys/qos_private.h
printf '#include <sys/qos.h>\n' > $D/qos.h   # pthread/qos.h asli butuh SDK userland (Availability.h); kernel cukup sys/qos.h
sed -i.bak 's|^#define _QOS_PRIVATE_H|#define _QOS_PRIVATE_H\n#ifndef __API_AVAILABLE\n#define __API_AVAILABLE(...)\n#endif|' $D/qos_private.h; rm -f $D/qos_private.h.bak
sed -i.bak -e 's|#include "kern/|#include "|' -e 's|#include "pthread/qos.h"|#include "qos.h"|' -e 's|#include "private/qos_private.h"|#include "qos_private.h"|' -e 's|#include <pthread/qos.h>|#include "qos.h"|' $D/*.h; rm -f $D/*.bak   # kern_internal.h memakai "kern/xxx.h" (relatif ke akar libpthread)
cp $S/kern_init.c $D/j2lp_init.c; cp $S/kern_support.c $D/j2lp_support.c; cp $S/kern_synch.c $D/j2lp_synch.c
# kext -> built-in: ganti pthread_start (kmod) dengan j2_pthread_start(void); buang pthread_stop
python3 - <<'PY'
import re
p = 'bsd/pthread/lp/j2lp_init.c'
s = open(p).read()
s = s.replace('kern_return_t pthread_start(kmod_info_t * ki, void *d);\n', 'kern_return_t j2_pthread_start(void);\n')
s = s.replace('kern_return_t pthread_stop(kmod_info_t *ki, void *d);\n', '')
s = s.replace('kern_return_t pthread_start(__unused kmod_info_t * ki, __unused void *d)', 'kern_return_t j2_pthread_start(void)')
s = re.sub(r'kern_return_t pthread_stop\(.*?\n}\n', '', s, flags=re.S)
s = s.replace('pthread_callbacks_t pthread_kern;\n', '')   # sudah didefinisikan di pthread_shims.c
s = re.sub(r'struct uthread\*\s*\ncurrent_uthread\(void\)\n\{.*?\n\}\n', '', s, flags=re.S)   # sudah ada di kern_proc.c
open(p, 'w').write(s)
PY

# --- bentrok header: xnu bsd/sys/pthread_internal.h memakai guard yang sama dengan kern_internal.h libpthread dan mendefinisikan
# struct ksyn_waitq_element sebagai blob opak 48 B (dipakai user.h: uus_kwe). Pakai definisi nyata libpthread di header xnu
# (56 B pada LP64; blob opak xnu 48 B terlalu kecil untuk struct libpthread-330.250.2), lalu buang definisi ganda dan beri kern_internal.h guard sendiri.
python3 - <<'PY'
import re
p = 'bsd/sys/pthread_internal.h'
s = open(p).read()
new = """struct ksyn_waitq_element {
	TAILQ_ENTRY(ksyn_waitq_element) kwe_list;	/* link to other list members */
	void *          kwe_kwqqueue;            	/* queue blocked on */
	struct thread * kwe_thread;
	uint16_t        kwe_state;			/* state */
	uint16_t        kwe_flags;
	uint32_t        kwe_lockseq;			/* the sequence of the entry */
	uint32_t	kwe_count;			/* upper bound on number of matches still pending */
	uint32_t 	kwe_psynchretval;		/* thread retval */
	void		*kwe_uth;			/* uthread */
};
_Static_assert(sizeof(struct ksyn_waitq_element) <= 64, "ksyn_waitq_element terlalu besar");"""
s2 = re.sub(r'struct ksyn_waitq_element \{.*?\n\};', lambda m: new, s, count=1, flags=re.S)
assert s2 != s
open(p, 'w').write(s2)
p = 'bsd/pthread/lp/kern_internal.h'
s = open(p).read()
s = s.replace('_SYS_PTHREAD_INTERNAL_H_', '_J2LP_KERN_INTERNAL_H_')
s2 = re.sub(r'struct ksyn_waitq_element \{.*?\n\};\n', '', s, count=1, flags=re.S)
assert s2 != s
open(p, 'w').write(s2)
PY

# guard semua header lp diberi prefiks J2LP_ (workqueue_internal.h memakai _WORKQUEUE_INTERNAL_H_ yang sama dengan xnu)
python3 - <<'PY'
import glob, re
for p in glob.glob('bsd/pthread/lp/*.h'):
    s = open(p).read()
    m = re.search(r'#ifndef\s+(\w+)\s*\n#define\s+\1\b', s)
    if m and not m.group(1).startswith('_J2LP_'):
        g = m.group(1)
        s = s.replace(g, '_J2LP' + (g if g.startswith('_') else '_' + g))
        open(p, 'w').write(s)
PY
# libpthread kern di sumber publik hanya punya cabang x86 untuk bsdthread_create dan setup_wqthread: tulis cabang arm64 sendiri
# (konvensi: x0..x5 = argumen _pthread_start / _pthread_wqthread, sp = puncak stack; lihat thread_set_wq_state{32,64} di osfmk/{arm,arm64}/status.c)
python3 - <<'PY'
p = 'bsd/pthread/lp/j2lp_support.c'
s = open(p).read()
a = '#else\n#error bsdthread_create  not defined for this architecture\n#endif\n'
b = '#else\n#error setup_wqthread  not defined for this architecture\n#endif\n'
assert a in s and b in s
a_new = """#elif defined(__arm64__)
	if (proc_is64bit_data(p)) {
		arm_thread_state64_t state;
		bzero(&state, sizeof(state));
		state.pc = (uint64_t)pthread_kern->proc_get_threadstart(p);
		state.x[0] = (uint64_t)user_pthread;
		state.x[1] = (uint64_t)th_thport;
		state.x[2] = (uint64_t)user_func;
		state.x[3] = (uint64_t)user_funcarg;
		state.x[4] = (uint64_t)user_stack;
		state.x[5] = (uint64_t)flags;
		state.sp = (uint64_t)user_stack & ~0xfULL;
		(void)pthread_kern->thread_set_wq_state64(th, (thread_state_t)&state);
	} else {
		arm_thread_state_t state;
		bzero(&state, sizeof(state));
		state.pc = (uint32_t)pthread_kern->proc_get_threadstart(p);
		state.r[0] = (uint32_t)user_pthread;
		state.r[1] = (uint32_t)th_thport;
		state.r[2] = (uint32_t)user_func;
		state.r[3] = (uint32_t)user_funcarg;
		state.r[4] = (uint32_t)user_stack;
		state.r[5] = (uint32_t)flags;
		state.sp = (uint32_t)user_stack & ~0xfu;
		(void)pthread_kern->thread_set_wq_state32(th, (thread_state_t)&state);
	}
#else
#error bsdthread_create  not defined for this architecture
#endif
"""
b_new = """#elif defined(__arm64__)
	if (proc_is64bit_data(p)) {
		arm_thread_state64_t state;
		bzero(&state, sizeof(state));
		state.pc = (uint64_t)wqstart_fnptr;
		state.x[0] = (uint64_t)addrs->self;
		state.x[1] = (uint64_t)kport;
		state.x[2] = (uint64_t)addrs->stack_bottom;
		state.x[3] = (uint64_t)kevent_list;
		state.x[4] = (uint64_t)upcall_flags;
		state.x[5] = (uint64_t)kevent_count;
		state.sp = (uint64_t)addrs->stack_top & ~0xfULL;
		int error = pthread_kern->thread_set_wq_state64(th, (thread_state_t)&state);
		if (error != KERN_SUCCESS) {
			panic(__func__ ": thread_set_wq_state failed: %d", error);
		}
	} else {
		arm_thread_state_t state;
		bzero(&state, sizeof(state));
		state.pc = (uint32_t)wqstart_fnptr;
		state.r[0] = (uint32_t)addrs->self;
		state.r[1] = (uint32_t)kport;
		state.r[2] = (uint32_t)addrs->stack_bottom;
		state.r[3] = (uint32_t)kevent_list;
		state.r[4] = (uint32_t)upcall_flags;
		state.r[5] = (uint32_t)kevent_count;
		state.sp = (uint32_t)addrs->stack_top & ~0xfu;
		int error = pthread_kern->thread_set_wq_state32(th, (thread_state_t)&state);
		if (error != KERN_SUCCESS) {
			panic(__func__ ": thread_set_wq_state failed: %d", error);
		}
	}
#else
#error setup_wqthread  not defined for this architecture
#endif
"""
s = s.replace(a, a_new, 1).replace(b, b_new, 1)
# mach_vm_map/mach_vm_allocate di kernel arm64 hanyalah STUB (mov x0,#0; ret) -> stack thread workqueue tak pernah teralokasi
# (terdiagnosis lewat gdb). Pakai varian *_kernel milik xnu-4903 (tag dilewatkan terpisah).
m1 = """mach_vm_map(vmap, &stackaddr, th_allocsize, page_size - 1,
			VM_MAKE_TAG(VM_MEMORY_STACK) | VM_FLAGS_ANYWHERE, NULL, 0, FALSE,
			VM_PROT_DEFAULT, VM_PROT_ALL, VM_INHERIT_DEFAULT);"""
n1 = """mach_vm_map_kernel(vmap, &stackaddr, th_allocsize, page_size - 1,
			VM_FLAGS_ANYWHERE, VM_MAP_KERNEL_FLAGS_NONE, VM_MEMORY_STACK, NULL, 0, FALSE,
			VM_PROT_DEFAULT, VM_PROT_ALL, VM_INHERIT_DEFAULT);"""
m2 = """mach_vm_allocate(vmap, &stackaddr, th_allocsize,
				VM_MAKE_TAG(VM_MEMORY_STACK) | VM_FLAGS_ANYWHERE);"""
n2 = """mach_vm_allocate_kernel(vmap, &stackaddr, th_allocsize,
				VM_FLAGS_ANYWHERE, VM_MEMORY_STACK);"""
assert m1 in s and m2 in s, 'sumber mach_vm_map/allocate berubah'
s = s.replace(m1, n1, 1).replace(m2, n2, 1)
n = s.count('FALSE, THREAD_UNINT, NULL, 0)')
assert n >= 1
s = s.replace('FALSE, THREAD_UNINT, NULL, 0)', 'FALSE, VM_KERN_MEMORY_NONE, THREAD_UNINT, NULL, 0)')   # vm_fault() xnu-4903 punya argumen tag tambahan
s = '#include <mach/vm_statistics.h>\n#ifndef VM_MAKE_TAG\n#define VM_MAKE_TAG(tag) ((tag) << 24)\n#endif\n' + s
open(p, 'w').write(s)
PY

# urutan include: file kext mengandalkan header SDK yang menarik proc_t/thread_t lebih dulu; di pohon xnu perlu eksplisit
python3 - <<'PY'
for f in ('j2lp_init', 'j2lp_support', 'j2lp_synch'):
    p = 'bsd/pthread/lp/%s.c' % f
    s = open(p).read()
    s = s.replace('extern void panic(const char *string, ...) __printflike(1,2) __dead2;', '/* panic: deklarasi lokal dibuang (macro panic xnu) */')
    # SYSCTL_INT di kernel masuk linker set (otomatis terdaftar); pendaftaran manual ala kext membuat SLIST berputar (self-loop)
    # sehingga sysctlbyname('kern.dtrace...') berputar selamanya [observasi gdb: x10 = sysctl__kern_pthread_mutex_default_policy, next = dirinya sendiri].
    s = s.replace('sysctl_register_oid(&sysctl__kern_pthread_mutex_default_policy);', '/* j2: sudah terdaftar lewat linker set */')
    open(p, 'w').write('#include <sys/param.h>\n#include <mach/mach_types.h>\n#include <kern/kern_types.h>\n#include <sys/proc_internal.h>\n' + s)
PY
for f in j2lp_init j2lp_support j2lp_synch; do printf 'bsd/pthread/lp/%s.c\tstandard\n' $f >> bsd/conf/files; done
for f in j2lp_init j2lp_support j2lp_synch; do printf '%s.o_CFLAGS_ADD\t+= -Wno-unused-parameter -Wno-missing-prototypes -Wno-error\n' $f >> bsd/conf/Makefile.template; done
# pthread_init(): daftarkan libpthread asli sebagai ganti tabel stub
python3 - <<'PY'
p = 'bsd/pthread/pthread_shims.c'
s = open(p).read()
old = '\t\tpthread_functions = &j2_pthread_functions;\n'
assert old in s, 'patch 1100 harus jalan dulu'
s = s.replace(old, '\t\t{ extern kern_return_t j2_pthread_start(void); (void)j2_pthread_start(); }\n', 1)
open(p, 'w').write(s)
PY
grep -n -B2 -A2 j2_pthread_start bsd/pthread/pthread_shims.c bsd/pthread/lp/j2lp_init.c | head -30
