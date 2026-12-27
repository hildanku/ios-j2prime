#!/bin/bash
# Dijalankan dalam xnu/. Uji layar tanpa userland: boot-arg j2_fbtest=1 -> thread kernel memetakan framebuffer loader (PA 0x7fafe000, 540x960,
# ARGB8888, pitch 2160; OBS: ADT/loader) lalu mengisi warna penuh bergantian (merah, hijau, biru, putih, hitam; 3 dtk masing-masing) dan
# menutup dgn 8 batang warna (putih, kuning, sian, hijau, magenta, merah, biru, hitam; kiri->kanan) + garis putih 4 px di tepi atas/bawah.
# Bila layar berubah, scanout LK masih hidup dan FB benar; urutan warna menunjukkan urutan kanal piksel. Tanpa boot-arg: tak ada efek. Hanya MT6737T.
set -euo pipefail
python3 - <<'PY'
p = 'bsd/kern/bsd_init.c'
s = open(p).read()
if 'j2-fbtest' not in s:
    a1 = '\nvoid\nbsd_init(void)\n{\n'
    assert s.count(a1) == 1, 'jangkar bsd_init tidak unik'
    fn = r'''
#if defined(ARM64_BOARD_CONFIG_MT6737T) /* j2-fbtest */
extern vm_offset_t ml_io_map(vm_offset_t phys_addr, vm_size_t size);
static int j2_fb_event;
static void
j2_fb_fill(volatile uint32_t *fb, uint32_t words_per_row, uint32_t w, uint32_t h, uint32_t color)
{
	uint32_t x, y;
	for (y = 0; y < h; y++) {
		for (x = 0; x < w; x++) {
			fb[y * words_per_row + x] = color;
		}
	}
}
static void
j2_fb_thread(void *param, wait_result_t wr)
{
	int t = 0, i;
	uint32_t W = 540, H = 960, PITCH = 2160, x, y;
	volatile uint32_t *fb;
	static const uint32_t cols[5] = { 0xffff0000, 0xff00ff00, 0xff0000ff, 0xffffffff, 0xff000000 };
	static const uint32_t bars[8] = { 0xffffffff, 0xffffff00, 0xff00ffff, 0xff00ff00, 0xffff00ff, 0xffff0000, 0xff0000ff, 0xff000000 };
	(void)param;
	(void)wr;
	PE_parse_boot_argn("j2_fbtest", &t, sizeof(t));
	if (!t) {
		thread_terminate_self();
	}
	fb = (volatile uint32_t *)ml_io_map(0x7fafe000UL, (vm_size_t)PITCH * H);
	printf("j2fb: FB va=%p\n", (void *)fb);
	if (!fb) {
		thread_terminate_self();
	}
	assert_wait_timeout((event_t)&j2_fb_event, THREAD_UNINT, 5000, NSEC_PER_MSEC);
	thread_block(THREAD_CONTINUE_NULL);
	for (i = 0; i < 5; i++) {
		j2_fb_fill(fb, PITCH / 4, W, H, cols[i]);
		printf("j2fb: warna %d (%#x)\n", i, cols[i]);
		assert_wait_timeout((event_t)&j2_fb_event, THREAD_UNINT, 3000, NSEC_PER_MSEC);
		thread_block(THREAD_CONTINUE_NULL);
	}
	for (y = 0; y < H; y++) {
		for (x = 0; x < W; x++) {
			uint32_t c = bars[x * 8 / W];
			if (y < 4 || y >= H - 4) {
				c = 0xffffffff;
			}
			fb[y * (PITCH / 4) + x] = c;
		}
	}
	printf("j2fb: batang warna selesai\n");
	thread_terminate_self();
}
#endif
'''
    s = s.replace(a1, fn + a1, 1)
    a2 = '\t\tbsd_init_kprintf("calling setconf\\n");\n\t\tsetconf();\n'
    assert s.count(a2) == 1, 'jangkar setconf tidak unik'
    st = '''#if defined(ARM64_BOARD_CONFIG_MT6737T) /* j2-fbtest */
		{
			static int j2_fb_started;
			if (!j2_fb_started) {
				thread_t j2_fb_th;
				j2_fb_started = 1;
				if (kernel_thread_start((thread_continue_t)j2_fb_thread, NULL, &j2_fb_th) == KERN_SUCCESS) {
					thread_deallocate(j2_fb_th);
				}
			}
		}
#endif
'''
    s = s.replace(a2, st + a2, 1)
    open(p, 'w').write(s)
PY
grep -c 'j2-fbtest' bsd/kern/bsd_init.c
