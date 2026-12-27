#!/bin/bash
# Dijalankan dalam xnu/. Diagnostik (butuh boot-arg `j2_exectrace=1`): sesudah root dipasang, kernel menghitung isi
# /System/Library/LaunchDaemons lewat VNOP_READDIR (mode lama DAN VNODE_READDIR_EXTENDED = yang dipakai getdirentries64/launchd),
# lalu mencoba vnode_lookup tiap nama yang diberikan readdir, dan mencetak: jumlah entri, jumlah lookup gagal (maks 12 nama), serta
# apakah nama cfprefsd/notifyd/distnoted/j2test terlihat. Tujuan: cek dugaan 'readdir/lookup HFS menghilangkan sebagian entri'
# (launchd tak pernah men-spawn cfprefsd/notifyd/distnoted dan plist baru tak termuat). Tanpa boot-arg: tak ada efek. Hanya MT6737T.
set -euo pipefail
python3 - <<'PY'
p = 'bsd/kern/bsd_init.c'
s = open(p).read()
if 'j2-dirtest' not in s:
    inc = '#include <sys/malloc.h>\n'
    assert s.count(inc) == 1, 'jangkar include malloc.h tidak unik/ada'
    s = s.replace(inc, inc + '#include <sys/uio_internal.h> /* j2-dirtest */\n#include <sys/dirent.h>\n', 1)
    decl = 'void bsd_utaskbootstrap(void);\n'
    assert s.count(decl) == 1, 'jangkar deklarasi bsd_utaskbootstrap tidak unik/ada'
    func = r'''
#if defined(ARM64_BOARD_CONFIG_MT6737T) /* j2-dirtest */
#define J2D "/System/Library/LaunchDaemons"
static void
j2_dirpass(vnode_t dvp, int ext, vfs_context_t ctx)
{
	char *buf = _MALLOC(8192, M_TEMP, M_WAITOK);
	char *path = _MALLOC(MAXPATHLEN, M_TEMP, M_WAITOK);
	char ubuf[UIO_SIZEOF(1)] __attribute__((aligned(8)));
	uio_t auio;
	int eof = 0, nent = 0, calls = 0, total = 0, lfail = 0, shown = 0, err = 0;
	int seen_cf = 0, seen_nf = 0, seen_dn = 0, seen_t = 0;
	if (buf == NULL || path == NULL) {
		goto out;
	}
	auio = uio_createwithbuffer(1, 0, UIO_SYSSPACE, UIO_READ, &ubuf[0], sizeof(ubuf));
	uio_setoffset(auio, 0);
	while (!eof && calls < 4000) {
		int used;
		char *p, *end;
		uio_reset(auio, uio_offset(auio), UIO_SYSSPACE, UIO_READ);
		uio_addiov(auio, CAST_USER_ADDR_T(buf), 8192);
		err = VNOP_READDIR(dvp, auio, ext ? VNODE_READDIR_EXTENDED : 0, &eof, &nent, ctx);
		calls++;
		if (err) {
			printf("j2dir: ext=%d readdir err=%d setelah %d entri\n", ext, err, total);
			break;
		}
		used = 8192 - (int)uio_resid(auio);
		if (used <= 0) {
			break;
		}
		p = buf;
		end = buf + used;
		while (p < end) {
			const char *nm;
			int reclen, namlen;
			vnode_t vp = NULLVP;
			if (ext) {
				struct direntry *de = (struct direntry *)p;
				reclen = de->d_reclen; namlen = de->d_namlen; nm = de->d_name;
			} else {
				struct dirent *de = (struct dirent *)p;
				reclen = de->d_reclen; namlen = de->d_namlen; nm = de->d_name;
			}
			if (reclen < 8 || p + reclen > end) {
				printf("j2dir: ext=%d reclen aneh %d\n", ext, reclen);
				eof = 1;
				break;
			}
			total++;
			if (namlen > 0 && namlen < 200) {
				snprintf(path, MAXPATHLEN, J2D "/%s", nm);
				if (!strcmp(path + sizeof(J2D), "com.apple.cfprefsd.xpc.daemon.plist")) seen_cf = 1;
				if (!strcmp(path + sizeof(J2D), "com.apple.notifyd.plist")) seen_nf = 1;
				if (!strcmp(path + sizeof(J2D), "com.apple.distnoted.xpc.daemon.plist")) seen_dn = 1;
				if (!strncmp(path + sizeof(J2D), "com.apple.j2test", 16)) seen_t++;
				if (vnode_lookup(path, 0, &vp, ctx)) {
					lfail++;
					if (shown++ < 12) {
						printf("j2dir: ext=%d lookup GAGAL: %.100s\n", ext, path);
					}
				} else {
					vnode_put(vp);
				}
			}
			p += reclen;
		}
	}
	printf("j2dir: ext=%d total=%d calls=%d lookup_gagal=%d cfprefsd=%d notifyd=%d distnoted=%d j2test=%d\n",
	    ext, total, calls, lfail, seen_cf, seen_nf, seen_dn, seen_t);
out:
	if (buf) {
		_FREE(buf, M_TEMP);
	}
	if (path) {
		_FREE(path, M_TEMP);
	}
}

static void
j2_dirtest(void)
{
	uint32_t v = 0;
	vnode_t dvp = NULLVP, vp = NULLVP;
	vfs_context_t ctx = vfs_context_kernel();
	int e;
	if (!(PE_parse_boot_argn("j2_exectrace", &v, sizeof(v)) && v)) {
		return;
	}
	if (vnode_lookup(J2D, 0, &dvp, ctx)) {
		printf("j2dir: vnode_lookup(" J2D ") gagal\n");
		return;
	}
	e = vnode_lookup(J2D "/com.apple.cfprefsd.xpc.daemon.plist", 0, &vp, ctx);
	printf("j2dir: lookup langsung cfprefsd.plist = %d\n", e);
	if (!e) {
		vnode_put(vp);
	}
	j2_dirpass(dvp, 0, ctx);
	j2_dirpass(dvp, 1, ctx);
	vnode_put(dvp);
}
#endif /* j2-dirtest */
'''
    s = s.replace(decl, decl + func, 1)
    call = '\tbsd_init_kprintf("calling bsd_utaskbootstrap\\n");\n'
    assert s.count(call) == 1, 'jangkar panggilan bsd_utaskbootstrap tidak unik/ada'
    s = s.replace(call, '#if defined(ARM64_BOARD_CONFIG_MT6737T)\n\tj2_dirtest();\n#endif\n' + call, 1)
    open(p, 'w').write(s)
PY
grep -c 'j2-dirtest\|j2_dirtest' bsd/kern/bsd_init.c
