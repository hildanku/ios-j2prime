/*
 * j2_crypto.c - implementasi kripto independen untuk port xnu-4903 MT6737T (ios-j2prime).
 *
 * Mengisi tabel `crypto_functions` yang di Apple diisi kext corecrypto (tidak tersedia).
 * Ditulis sendiri dari spesifikasi publik: FIPS 180-4 (SHA-2), RFC 1321 (MD5), FIPS 197 (AES).
 * TIDAK memakai/menyalin kode apple/corecrypto (lisensinya melarang). SHA1, SHA256, ccdigest_* dan
 * cchmac_* dipakai dari pohon xnu sendiri (osfmk/corecrypto, APSL).
 *
 * Cakupan: MD5, SHA1, SHA256, SHA384, SHA512, HMAC, AES-ECB/CBC, ccrng. Entri lain di tabel
 * (GCM, XTS, DES, RSA, ...) sengaja NULL: memanggilnya = data abort (jelas terlihat, bukan hasil salah).
 * CATATAN: AES ini byte-wise & tidak constant-time (cukup untuk bring-up; ganti sebelum dipakai sungguhan).
 */
#include <stdint.h>
#include <stddef.h>
#include <corecrypto/cc.h>
#include <corecrypto/cc_error.h>
#include <corecrypto/ccdigest.h>
#include <corecrypto/cchmac.h>
#include <corecrypto/ccmode.h>
#include <corecrypto/ccsha1.h>
#include <corecrypto/ccsha2.h>
#include <corecrypto/ccrng.h>
#include <libkern/crypto/register_crypto.h>

#define J2_MEMCPY __builtin_memcpy
#define J2_MEMSET __builtin_memset

extern void read_random(void *buffer, unsigned int numbytes);

#include "j2_crypto_tables.inc"

/* ------------------------------------------------------------------ util */
static inline uint32_t ld32le(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static inline void st32le(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24); }
static inline uint64_t ld64be(const uint8_t *p) { uint64_t v = 0; for (int i = 0; i < 8; i++) v = v << 8 | p[i]; return v; }
static inline void st64be(uint8_t *p, uint64_t v) { for (int i = 7; i >= 0; i--) { p[i] = (uint8_t)v; v >>= 8; } }
static inline void st64le(uint8_t *p, uint64_t v) { for (int i = 0; i < 8; i++) { p[i] = (uint8_t)v; v >>= 8; } }
static inline uint32_t rol32(uint32_t x, unsigned n) { return x << n | x >> (32 - n); }
static inline uint64_t ror64(uint64_t x, unsigned n) { return x >> n | x << (64 - n); }

/* ------------------------------------------------------------------- MD5 */
static const uint8_t j2_md5_s[64] = {
	7, 12, 17, 22, 7, 12, 17, 22, 7, 12, 17, 22, 7, 12, 17, 22,
	5, 9, 14, 20, 5, 9, 14, 20, 5, 9, 14, 20, 5, 9, 14, 20,
	4, 11, 16, 23, 4, 11, 16, 23, 4, 11, 16, 23, 4, 11, 16, 23,
	6, 10, 15, 21, 6, 10, 15, 21, 6, 10, 15, 21, 6, 10, 15, 21,
};
static const uint32_t j2_md5_iv[4] = { 0x67452301U, 0xefcdab89U, 0x98badcfeU, 0x10325476U };

static void
j2_md5_compress(ccdigest_state_t st, size_t nblocks, const void *data)
{
	uint32_t *h = ccdigest_u32(st);
	const uint8_t *p = data;
	while (nblocks--) {
		uint32_t m[16];
		for (int i = 0; i < 16; i++) m[i] = ld32le(p + 4 * i);
		uint32_t a = h[0], b = h[1], c = h[2], d = h[3];
		for (int i = 0; i < 64; i++) {
			uint32_t f; int g;
			if (i < 16)      { f = (b & c) | (~b & d); g = i; }
			else if (i < 32) { f = (d & b) | (~d & c); g = (5 * i + 1) & 15; }
			else if (i < 48) { f = b ^ c ^ d;          g = (3 * i + 5) & 15; }
			else             { f = c ^ (b | ~d);       g = (7 * i) & 15; }
			uint32_t t = d; d = c; c = b;
			b = b + rol32(a + f + j2_md5_K[i] + m[g], j2_md5_s[i]);
			a = t;
		}
		h[0] += a; h[1] += b; h[2] += c; h[3] += d;
		p += 64;
	}
}

static void
j2_md5_final(const struct ccdigest_info *di, ccdigest_ctx_t ctx, unsigned char *digest)
{
	ccdigest_nbits(di, ctx) += (uint64_t)ccdigest_num(di, ctx) * 8;
	ccdigest_data(di, ctx)[ccdigest_num(di, ctx)++] = 0x80;
	if (ccdigest_num(di, ctx) > 64 - 8) {
		while (ccdigest_num(di, ctx) < 64) ccdigest_data(di, ctx)[ccdigest_num(di, ctx)++] = 0;
		di->compress(ccdigest_state(di, ctx), 1, ccdigest_data(di, ctx));
		ccdigest_num(di, ctx) = 0;
	}
	while (ccdigest_num(di, ctx) < 64 - 8) ccdigest_data(di, ctx)[ccdigest_num(di, ctx)++] = 0;
	st64le(ccdigest_data(di, ctx) + 56, ccdigest_nbits(di, ctx));
	di->compress(ccdigest_state(di, ctx), 1, ccdigest_data(di, ctx));
	for (int i = 0; i < 4; i++) st32le(digest + 4 * i, ccdigest_state_u32(di, ctx)[i]);
}

static const unsigned char j2_oid_md5[] = "\x06\x08\x2A\x86\x48\x86\xF7\x0D\x02\x05";
static const struct ccdigest_info j2_md5_di = {
	.output_size = 16, .state_size = 16, .block_size = 64,
	.oid_size = sizeof(j2_oid_md5) - 1, .oid = j2_oid_md5,
	.initial_state = j2_md5_iv, .compress = j2_md5_compress, .final = j2_md5_final,
};

/* ------------------------------------------------------------ SHA-384/512 */
static void
j2_sha512_compress(ccdigest_state_t st, size_t nblocks, const void *data)
{
	uint64_t *h = ccdigest_u64(st);
	const uint8_t *p = data;
	while (nblocks--) {
		uint64_t w[80];
		for (int i = 0; i < 16; i++) w[i] = ld64be(p + 8 * i);
		for (int i = 16; i < 80; i++) {
			uint64_t s0 = ror64(w[i - 15], 1) ^ ror64(w[i - 15], 8) ^ (w[i - 15] >> 7);
			uint64_t s1 = ror64(w[i - 2], 19) ^ ror64(w[i - 2], 61) ^ (w[i - 2] >> 6);
			w[i] = w[i - 16] + s0 + w[i - 7] + s1;
		}
		uint64_t a = h[0], b = h[1], c = h[2], d = h[3], e = h[4], f = h[5], g = h[6], hh = h[7];
		for (int i = 0; i < 80; i++) {
			uint64_t S1 = ror64(e, 14) ^ ror64(e, 18) ^ ror64(e, 41);
			uint64_t ch = (e & f) ^ (~e & g);
			uint64_t t1 = hh + S1 + ch + j2_sha512_K[i] + w[i];
			uint64_t S0 = ror64(a, 28) ^ ror64(a, 34) ^ ror64(a, 39);
			uint64_t mj = (a & b) ^ (a & c) ^ (b & c);
			uint64_t t2 = S0 + mj;
			hh = g; g = f; f = e; e = d + t1; d = c; c = b; b = a; a = t1 + t2;
		}
		h[0] += a; h[1] += b; h[2] += c; h[3] += d; h[4] += e; h[5] += f; h[6] += g; h[7] += hh;
		p += 128;
	}
}

static void
j2_sha512_final(const struct ccdigest_info *di, ccdigest_ctx_t ctx, unsigned char *digest)
{
	ccdigest_nbits(di, ctx) += (uint64_t)ccdigest_num(di, ctx) * 8;
	ccdigest_data(di, ctx)[ccdigest_num(di, ctx)++] = 0x80;
	if (ccdigest_num(di, ctx) > 128 - 16) {
		while (ccdigest_num(di, ctx) < 128) ccdigest_data(di, ctx)[ccdigest_num(di, ctx)++] = 0;
		di->compress(ccdigest_state(di, ctx), 1, ccdigest_data(di, ctx));
		ccdigest_num(di, ctx) = 0;
	}
	while (ccdigest_num(di, ctx) < 128 - 8) ccdigest_data(di, ctx)[ccdigest_num(di, ctx)++] = 0;
	/* panjang 128-bit big-endian; separuh atas selalu 0 (nbits 64-bit) */
	st64be(ccdigest_data(di, ctx) + 128 - 8, ccdigest_nbits(di, ctx));
	di->compress(ccdigest_state(di, ctx), 1, ccdigest_data(di, ctx));
	unsigned char full[64];
	for (int i = 0; i < 8; i++) st64be(full + 8 * i, ccdigest_state_u64(di, ctx)[i]);
	J2_MEMCPY(digest, full, di->output_size);
}

static const unsigned char j2_oid_sha384[] = "\x06\x09\x60\x86\x48\x01\x65\x03\x04\x02\x02";
static const unsigned char j2_oid_sha512[] = "\x06\x09\x60\x86\x48\x01\x65\x03\x04\x02\x03";
static const struct ccdigest_info j2_sha384_di = {
	.output_size = 48, .state_size = 64, .block_size = 128,
	.oid_size = sizeof(j2_oid_sha384) - 1, .oid = j2_oid_sha384,
	.initial_state = j2_sha384_iv, .compress = j2_sha512_compress, .final = j2_sha512_final,
};
static const struct ccdigest_info j2_sha512_di = {
	.output_size = 64, .state_size = 64, .block_size = 128,
	.oid_size = sizeof(j2_oid_sha512) - 1, .oid = j2_oid_sha512,
	.initial_state = j2_sha512_iv, .compress = j2_sha512_compress, .final = j2_sha512_final,
};

/* ----------------------------------------- pembungkus ccdigest generik */
static void
j2_ccdigest_final(const struct ccdigest_info *di, ccdigest_ctx_t ctx, void *digest)
{
	di->final(di, ctx, digest);
}

static void
j2_ccdigest(const struct ccdigest_info *di, unsigned long len, const void *data, void *digest)
{
	ccdigest_di_decl(di, ctx);
	ccdigest_init(di, ctx);
	ccdigest_update(di, ctx, len, data);
	di->final(di, ctx, digest);
	ccdigest_di_clear(di, ctx);
}

/* -------------------------------------------------------------------- AES */
struct j2_aes_ctx {
	uint32_t nr;       /* jumlah ronde: 10/12/14 */
	uint32_t pad[3];
	uint8_t rk[16 * 15];
};  /* 256 byte, <= AES_CBC_CTX_MAX_SIZE (280) */

static inline uint8_t xtime(uint8_t x) { return (uint8_t)((x << 1) ^ ((x >> 7) * 0x1b)); }
static uint8_t
gmul(uint8_t a, uint8_t b)
{
	uint8_t r = 0;
	while (b) { if (b & 1) r ^= a; a = xtime(a); b >>= 1; }
	return r;
}

static int
j2_aes_setkey(struct j2_aes_ctx *c, size_t key_len, const void *key)
{
	if (key_len != 16 && key_len != 24 && key_len != 32) return CCERR_PARAMETER;
	const unsigned nk = (unsigned)key_len / 4, nr = nk + 6, total = 4 * (nr + 1);
	uint8_t rcon = 1;
	c->nr = nr;
	J2_MEMCPY(c->rk, key, key_len);
	for (unsigned i = nk; i < total; i++) {
		uint8_t t[4];
		J2_MEMCPY(t, c->rk + 4 * (i - 1), 4);
		if (i % nk == 0) {
			uint8_t t0 = t[0];
			t[0] = j2_sbox[t[1]] ^ rcon; t[1] = j2_sbox[t[2]]; t[2] = j2_sbox[t[3]]; t[3] = j2_sbox[t0];
			rcon = xtime(rcon);
		} else if (nk > 6 && i % nk == 4) {
			for (int k = 0; k < 4; k++) t[k] = j2_sbox[t[k]];
		}
		for (int k = 0; k < 4; k++) c->rk[4 * i + k] = c->rk[4 * (i - nk) + k] ^ t[k];
	}
	return 0;
}

static void
j2_aes_enc_block(const struct j2_aes_ctx *c, const uint8_t *in, uint8_t *out)
{
	uint8_t s[16], t[16];
	for (int i = 0; i < 16; i++) s[i] = in[i] ^ c->rk[i];
	for (unsigned r = 1; r <= c->nr; r++) {
		for (int col = 0; col < 4; col++)
			for (int row = 0; row < 4; row++)
				t[row + 4 * col] = j2_sbox[s[row + 4 * ((col + row) & 3)]];   /* SubBytes+ShiftRows */
		if (r < c->nr) {
			for (int col = 0; col < 4; col++) {
				uint8_t *a = t + 4 * col;
				uint8_t a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3];
				s[4 * col + 0] = xtime(a0) ^ (xtime(a1) ^ a1) ^ a2 ^ a3;
				s[4 * col + 1] = a0 ^ xtime(a1) ^ (xtime(a2) ^ a2) ^ a3;
				s[4 * col + 2] = a0 ^ a1 ^ xtime(a2) ^ (xtime(a3) ^ a3);
				s[4 * col + 3] = (xtime(a0) ^ a0) ^ a1 ^ a2 ^ xtime(a3);
			}
		} else {
			J2_MEMCPY(s, t, 16);
		}
		for (int i = 0; i < 16; i++) s[i] ^= c->rk[16 * r + i];
	}
	J2_MEMCPY(out, s, 16);
}

static void
j2_aes_dec_block(const struct j2_aes_ctx *c, const uint8_t *in, uint8_t *out)
{
	uint8_t s[16], t[16];
	for (int i = 0; i < 16; i++) s[i] = in[i] ^ c->rk[16 * c->nr + i];
	for (int r = (int)c->nr - 1; r >= 0; r--) {
		for (int col = 0; col < 4; col++)
			for (int row = 0; row < 4; row++)
				t[row + 4 * ((col + row) & 3)] = j2_isbox[s[row + 4 * col]];   /* InvShiftRows+InvSubBytes */
		for (int i = 0; i < 16; i++) t[i] ^= c->rk[16 * r + i];
		if (r > 0) {
			for (int col = 0; col < 4; col++) {
				uint8_t *a = t + 4 * col;
				uint8_t a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3];
				s[4 * col + 0] = gmul(a0, 14) ^ gmul(a1, 11) ^ gmul(a2, 13) ^ gmul(a3, 9);
				s[4 * col + 1] = gmul(a0, 9) ^ gmul(a1, 14) ^ gmul(a2, 11) ^ gmul(a3, 13);
				s[4 * col + 2] = gmul(a0, 13) ^ gmul(a1, 9) ^ gmul(a2, 14) ^ gmul(a3, 11);
				s[4 * col + 3] = gmul(a0, 11) ^ gmul(a1, 13) ^ gmul(a2, 9) ^ gmul(a3, 14);
			}
		} else {
			J2_MEMCPY(s, t, 16);
		}
	}
	J2_MEMCPY(out, s, 16);
}

static int
j2_ecb_init(const struct ccmode_ecb *m, ccecb_ctx *ctx, size_t kl, const void *key)
{
	(void)m;
	return j2_aes_setkey((struct j2_aes_ctx *)ctx, kl, key);
}
static int
j2_ecb_enc(const ccecb_ctx *ctx, size_t n, const void *in, void *out)
{
	for (size_t i = 0; i < n; i++) j2_aes_enc_block((const struct j2_aes_ctx *)ctx, (const uint8_t *)in + 16 * i, (uint8_t *)out + 16 * i);
	return 0;
}
static int
j2_ecb_dec(const ccecb_ctx *ctx, size_t n, const void *in, void *out)
{
	for (size_t i = 0; i < n; i++) j2_aes_dec_block((const struct j2_aes_ctx *)ctx, (const uint8_t *)in + 16 * i, (uint8_t *)out + 16 * i);
	return 0;
}
static int
j2_cbc_init(const struct ccmode_cbc *m, cccbc_ctx *ctx, size_t kl, const void *key)
{
	(void)m;
	return j2_aes_setkey((struct j2_aes_ctx *)ctx, kl, key);
}
static int
j2_cbc_enc(const cccbc_ctx *ctx, cccbc_iv *iv_, size_t n, const void *in, void *out)
{
	uint8_t *iv = (uint8_t *)iv_, x[16];
	for (size_t i = 0; i < n; i++) {
		const uint8_t *p = (const uint8_t *)in + 16 * i;
		uint8_t *o = (uint8_t *)out + 16 * i;
		for (int k = 0; k < 16; k++) x[k] = p[k] ^ iv[k];
		j2_aes_enc_block((const struct j2_aes_ctx *)ctx, x, o);
		J2_MEMCPY(iv, o, 16);
	}
	return 0;
}
static int
j2_cbc_dec(const cccbc_ctx *ctx, cccbc_iv *iv_, size_t n, const void *in, void *out)
{
	uint8_t *iv = (uint8_t *)iv_, save[16], x[16];
	for (size_t i = 0; i < n; i++) {
		const uint8_t *p = (const uint8_t *)in + 16 * i;
		uint8_t *o = (uint8_t *)out + 16 * i;
		J2_MEMCPY(save, p, 16);                 /* in == out dibolehkan */
		j2_aes_dec_block((const struct j2_aes_ctx *)ctx, save, x);
		for (int k = 0; k < 16; k++) o[k] = x[k] ^ iv[k];
		J2_MEMCPY(iv, save, 16);
	}
	return 0;
}

static const struct ccmode_ecb j2_aes_ecb_enc = { .size = sizeof(struct j2_aes_ctx), .block_size = 16, .init = j2_ecb_init, .ecb = j2_ecb_enc };
static const struct ccmode_ecb j2_aes_ecb_dec = { .size = sizeof(struct j2_aes_ctx), .block_size = 16, .init = j2_ecb_init, .ecb = j2_ecb_dec };
static const struct ccmode_cbc j2_aes_cbc_enc = { .size = sizeof(struct j2_aes_ctx), .block_size = 16, .init = j2_cbc_init, .cbc = j2_cbc_enc, .custom = NULL };
static const struct ccmode_cbc j2_aes_cbc_dec = { .size = sizeof(struct j2_aes_ctx), .block_size = 16, .init = j2_cbc_init, .cbc = j2_cbc_dec, .custom = NULL };

/* ------------------------------------------------------------------ ccrng */
static int
j2_rng_generate(struct ccrng_state *rng, size_t outlen, void *out)
{
	(void)rng;
	uint8_t *p = out;
	while (outlen) {
		unsigned n = outlen > 0x10000 ? 0x10000 : (unsigned)outlen;
		read_random(p, n);
		p += n; outlen -= n;
	}
	return 0;
}
static struct ccrng_state j2_rng_state = { .generate = j2_rng_generate };
static struct ccrng_state *
j2_ccrng(int *error)
{
	if (error) *error = 0;
	return &j2_rng_state;
}

/* ---------------------------------------------------------------- tabel */
static struct crypto_functions j2_crypto_funcs = {
	.ccdigest_init_fn = ccdigest_init,
	.ccdigest_update_fn = ccdigest_update,
	.ccdigest_final_fn = j2_ccdigest_final,
	.ccdigest_fn = j2_ccdigest,
	.ccmd5_di = &j2_md5_di,
	.ccsha1_di = &ccsha1_eay_di,
	.ccsha256_di = &ccsha256_ltc_di,
	.ccsha384_di = &j2_sha384_di,
	.ccsha512_di = &j2_sha512_di,
	.cchmac_init_fn = cchmac_init,
	.cchmac_update_fn = cchmac_update,
	.cchmac_final_fn = cchmac_final,
	.cchmac_fn = cchmac,
	.ccaes_ecb_encrypt = &j2_aes_ecb_enc,
	.ccaes_ecb_decrypt = &j2_aes_ecb_dec,
	.ccaes_cbc_encrypt = &j2_aes_cbc_enc,
	.ccaes_cbc_decrypt = &j2_aes_cbc_dec,
	.ccrng_fn = j2_ccrng,
};

void
j2_crypto_register(void)
{
	(void)register_crypto_functions(&j2_crypto_funcs);
}
