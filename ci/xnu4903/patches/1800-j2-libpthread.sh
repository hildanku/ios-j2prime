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
open(p, 'w').write(s)
PY

# --- bentrok header: xnu bsd/sys/pthread_internal.h memakai guard yang sama dengan kern_internal.h libpthread dan mendefinisikan
# struct ksyn_waitq_element sebagai blob opak 48 B (dipakai user.h: uus_kwe). Pakai definisi nyata libpthread di header xnu
# (ukuran sama: 48 B LP64), lalu buang definisi ganda dan beri kern_internal.h guard sendiri.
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
_Static_assert(sizeof(struct ksyn_waitq_element) == 48, "ksyn_waitq_element harus 48 B (uus_kwe di user.h)");"""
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
