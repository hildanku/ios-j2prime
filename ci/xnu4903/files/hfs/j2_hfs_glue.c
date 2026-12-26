/* Pengganti hfs_iokit.cpp (kelas IOService kext HFS): HFS di sini bagian kernel, jadi didaftarkan langsung dari bsd_init. */
#include "j2-hfs-config.h"
#include <mach/mach_types.h>
#include <sys/param.h>
#include <sys/systm.h>
#include <sys/mount.h>
#include <sys/vnode.h>
#include <libkern/libkern.h>
#include "hfs_iokit.h"
#include "hfs.h"
#include "hfs_dbg.h"
#include "../hfs_encodings/hfs_encodings.h"

#ifndef panic_on_assert
bool panic_on_assert;
#endif

extern struct vnodeopv_desc hfs_vnodeop_opv_desc;
extern struct vnodeopv_desc hfs_specop_opv_desc;
extern struct vnodeopv_desc hfs_fifoop_opv_desc;
extern struct vfsops hfs_vfsops;

extern void hfs_converterinit(void);
static vfstable_t j2_hfs_vfs_handle;

#ifndef VFS_TBLVNOP_SECLUDE_RENAME
#define VFS_TBLVNOP_SECLUDE_RENAME 0
#endif

int
j2_hfs_register(void)
{
	static struct vnodeopv_desc *op_descs[] = {
		&hfs_vnodeop_opv_desc,
		&hfs_specop_opv_desc,
#if FIFO
		&hfs_fifoop_opv_desc,
#endif
	};
	struct vfs_fsentry vfe = {
		.vfe_vfsops = &hfs_vfsops,
		.vfe_vopcnt = sizeof(op_descs) / sizeof(*op_descs),
		.vfe_opvdescs = op_descs,
		.vfe_fsname = "hfs",
		.vfe_flags = (VFS_TBLNOTYPENUM | VFS_TBLLOCALVOL | VFS_TBLREADDIR_EXTENDED
		    | VFS_TBL64BITREADY | VFS_TBLVNOP_PAGEOUTV2 | VFS_TBLVNOP_PAGEINV2
		    | VFS_TBLTHREADSAFE | VFS_TBLCANMOUNTROOT | VFS_TBLVNOP_SECLUDE_RENAME
		    | VFS_TBLNATIVEXATTR)
	};
	hfs_converterinit();
	int ret = vfs_fsadd(&vfe, &j2_hfs_vfs_handle);
	if (ret) {
		printf("hfs: vfs_fsadd failed: %d!\n", ret);
		j2_hfs_vfs_handle = NULL;
		return ret;
	}
	hfs_init_zones();
	/* hfs_sysctl_register() TIDAK dipanggil: di dalam kernel makro SYSCTL_* sudah terdaftar otomatis (linker set);
	 * mendaftarkan ulang membuat daftar oid melingkar -> sysctl_register_oid berputar selamanya (dugaan dari hang di QEMU, belum diverifikasi). */
	printf("hfs: registered (built-in)\n");
	return 0;
}

int hfs_is_ejectable(const char *cdev_name) { (void)cdev_name; return 0; }

void
hfs_iterate_media_with_content(const char *content_uuid_cstring, int (*func)(const char *, const char *, void *), void *arg)
{
	(void)content_uuid_cstring; (void)func; (void)arg;   /* tak ada enumerasi IOMedia di port ini */
}

kern_return_t
hfs_get_platform_serial_number(char *serial_number_str, uint32_t len)
{
	if (len) serial_number_str[0] = '\0';
	return KERN_NOT_SUPPORTED;
}
