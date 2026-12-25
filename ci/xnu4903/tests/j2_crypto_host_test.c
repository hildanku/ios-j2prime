/* Uji host untuk j2_crypto.c: dibandingkan dengan keluaran referensi (python hashlib / openssl) yang diberikan lewat stdin.
 * Format baris stdin:  HASH <md5|sha1|sha256|sha384|sha512> <hex data> <hex digest>
 *                      HMAC <hash> <hex key> <hex data> <hex mac>
 *                      CBC  <enc|dec> <hex key> <hex iv> <hex in> <hex out>
 *                      ECB  <enc|dec> <hex key> <hex in> <hex out>                                                 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <corecrypto/ccdigest.h>
#include <corecrypto/cchmac.h>
#include <corecrypto/ccmode.h>
#include <libkern/crypto/register_crypto.h>
extern void j2_crypto_register(void);
crypto_functions_t g_crypto_funcs; /* pengganti libkern/crypto/register_crypto.c */
int register_crypto_functions(const crypto_functions_t f) { if (g_crypto_funcs) return -1; g_crypto_funcs = f; return 0; }
void read_random(void *b, unsigned n) { memset(b, 0xa5, n); }
static size_t unhex(const char *s, uint8_t *o) { size_t n = strlen(s) / 2; for (size_t i = 0; i < n; i++) { unsigned v; sscanf(s + 2 * i, "%2x", &v); o[i] = v; } return n; }
static const struct ccdigest_info *di(const char *n) {
	crypto_functions_t f = g_crypto_funcs;
	if (!strcmp(n, "md5")) return f->ccmd5_di; if (!strcmp(n, "sha1")) return f->ccsha1_di;
	if (!strcmp(n, "sha256")) return f->ccsha256_di; if (!strcmp(n, "sha384")) return f->ccsha384_di; return f->ccsha512_di;
}
int main(void) {
	static char l[1 << 20], a[16][1 << 19]; static uint8_t b[16][1 << 18], out[1 << 18], iv[16];
	int fail = 0, n = 0; j2_crypto_register();
	if (!g_crypto_funcs) { puts("registrasi gagal"); return 1; }
	while (fgets(l, sizeof l, stdin)) {
		int k = sscanf(l, "%s %s %s %s %s %s", a[0], a[1], a[2], a[3], a[4], a[5]); if (k < 4) continue;
		size_t la, lb, lc; int ok = 0;
		if (!strcmp(a[0], "HASH")) {
			const struct ccdigest_info *d = di(a[1]); la = unhex(a[2], b[0]); lb = unhex(a[3], b[1]);
			// inkremental: pecah data tak beraturan, uji juga jalur ccdigest_fn
			ccdigest_di_decl(d, c); g_crypto_funcs->ccdigest_init_fn(d, c);
			size_t off = 0, st = 1; while (off < la) { size_t m = st % 97 + 1; if (m > la - off) m = la - off; g_crypto_funcs->ccdigest_update_fn(d, c, m, b[0] + off); off += m; st += 13; }
			g_crypto_funcs->ccdigest_final_fn(d, c, out); ok = !memcmp(out, b[1], lb) && lb == d->output_size;
			memset(out, 0, sizeof out); g_crypto_funcs->ccdigest_fn(d, la, b[0], out); ok = ok && !memcmp(out, b[1], lb);
		} else if (!strcmp(a[0], "HMAC")) {
			const struct ccdigest_info *d = di(a[1]); la = unhex(a[2], b[0]); lb = unhex(a[3], b[1]); lc = unhex(a[4], b[2]);
			cchmac_di_decl(d, h); g_crypto_funcs->cchmac_init_fn(d, h, la, b[0]); g_crypto_funcs->cchmac_update_fn(d, h, lb, b[1]);
			g_crypto_funcs->cchmac_final_fn(d, h, out); ok = !memcmp(out, b[2], lc);
			memset(out, 0, sizeof out); g_crypto_funcs->cchmac_fn(d, la, b[0], lb, b[1], out); ok = ok && !memcmp(out, b[2], lc);
		} else if (!strcmp(a[0], "CBC")) {
			int enc = !strcmp(a[1], "enc"); const struct ccmode_cbc *m = enc ? g_crypto_funcs->ccaes_cbc_encrypt : g_crypto_funcs->ccaes_cbc_decrypt;
			la = unhex(a[2], b[0]); unhex(a[3], iv); lb = unhex(a[4], b[1]); lc = unhex(a[5], b[2]);
			cccbc_ctx_decl(m->size, ctx); cccbc_init(m, ctx, la, b[0]); cccbc_iv_decl(16, ivc); memcpy(ivc, iv, 16);
			cccbc_update(m, ctx, ivc, lb / 16, b[1], out); ok = !memcmp(out, b[2], lc);
			// in-place
			memcpy(out, b[1], lb); memcpy(ivc, iv, 16); cccbc_update(m, ctx, ivc, lb / 16, out, out); ok = ok && !memcmp(out, b[2], lc);
		} else if (!strcmp(a[0], "ECB")) {
			int enc = !strcmp(a[1], "enc"); const struct ccmode_ecb *m = enc ? g_crypto_funcs->ccaes_ecb_encrypt : g_crypto_funcs->ccaes_ecb_decrypt;
			la = unhex(a[2], b[0]); lb = unhex(a[3], b[1]); lc = unhex(a[4], b[2]);
			ccecb_ctx_decl(m->size, ctx); ccecb_init(m, ctx, la, b[0]); ccecb_update(m, ctx, lb / 16, b[1], out); ok = !memcmp(out, b[2], lc);
		}
		n++; if (!ok) { fail++; printf("GAGAL: %s %s (len %zu)\n", a[0], a[1], strlen(a[2]) / 2); }
	}
	printf("%d uji, %d gagal\n", n, fail); return fail != 0;
}
