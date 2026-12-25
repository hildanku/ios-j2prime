#!/bin/bash
# Dijalankan dalam xnu/ oleh build.sh. Menambah libkern/crypto/j2_crypto.c (+tabel) dan mendaftarkan tabel crypto_functions
# sebelum bsd_early_init (setelah PRNG). Sumber ada di ci/xnu4903/files/ (dibangun sendiri, bukan kode apple/corecrypto).
set -euo pipefail
FILES=$(cd "$(dirname "$0")/../files" && pwd)
cp "$FILES/j2_crypto.c" "$FILES/j2_crypto_tables.inc" libkern/crypto/
grep -q 'j2_crypto.c' libkern/conf/files || sed -i.bak 's|^libkern/crypto/corecrypto_sha2.c\(.*\)$|&\nlibkern/crypto/j2_crypto.c\t\t\tstandard|' libkern/conf/files
grep -n 'j2_crypto' libkern/conf/files
grep -q 'j2_crypto_register' osfmk/kern/startup.c || sed -i.bak 's|^\(\t*\)j2_prng_register();|\1j2_prng_register();\n\1{ extern void j2_crypto_register(void); j2_crypto_register(); }|' osfmk/kern/startup.c
grep -n -B2 -A2 'j2_crypto_register' osfmk/kern/startup.c
