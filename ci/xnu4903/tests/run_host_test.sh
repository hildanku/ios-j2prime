#!/bin/bash
# Uji host j2_crypto.c terhadap hashlib/openssl. Pakai: run_host_test.sh [XNU_DIR]
set -euo pipefail
HERE=$(cd "$(dirname "$0")" && pwd); X=${1:-$HERE/../../../kernel-src/xnu-4903.270.47}; X=$(cd "$X" && pwd)
T=$(mktemp -d); C=$X/osfmk/corecrypto
SRCS=(cc/src/cc_clear.c cc/src/cc_try_abort.c ccdigest/src/ccdigest_init.c ccdigest/src/ccdigest_update.c cchmac/src/cchmac.c cchmac/src/cchmac_init.c
      cchmac/src/cchmac_update.c cchmac/src/cchmac_final.c ccsha1/src/ccdigest_final_64be.c ccsha1/src/ccsha1_eay.c ccsha1/src/ccsha1_initial_state.c
      ccsha2/src/ccsha256_K.c ccsha2/src/ccsha256_initial_state.c ccsha2/src/ccsha256_ltc_compress.c ccsha2/src/ccsha256_ltc_di.c)
FILES=(); for s in "${SRCS[@]}"; do FILES+=("$C/$s"); done
INC=(-I"$X/EXTERNAL_HEADERS" -I"$X/libkern" -I"$HERE/../files")
for d in ccsha1 ccsha2 ccdigest cchmac cc ccn; do INC+=(-I"$C/$d/src"); done
clang -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -fno-sanitize=bounds,alignment -Wall -Wno-unused -Wno-deprecated-declarations "${INC[@]}" -o "$T/t" \
  "$HERE/j2_crypto_host_test.c" "$HERE/../files/j2_crypto.c" "${FILES[@]}"
python3 "$HERE/gen_vectors.py" | "$T/t"
