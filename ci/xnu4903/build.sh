#!/bin/bash
# Bangun xnu-4903.270.47 (macOS 10.14.6) di runner macOS. Percobaan awal: baseline BCM2837 (Cortex-A53) TANPA patch kita,
# untuk membuktikan toolchain modern mengkompilasi source 2018. Dipanggil dari .github/workflows/xnu4903.yml.
# Env: MACHINE_CONFIG (default BCM2837), KERNEL_CONFIG (DEVELOPMENT), PATCH_DIR (opsional: patch/skrip dalam ci/xnu4903/patches)
set -uo pipefail
: "${MACHINE_CONFIG:=BCM2837}" "${KERNEL_CONFIG:=RELEASE}"   # RELEASE+ARM: xnu mematikan CTF (dtrace ctf* tak perlu)
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
W=${W:-$PWD/work}; mkdir -p "$W"; cd "$W"
REL=https://raw.githubusercontent.com/apple-oss-distributions/distribution-macOS/macos-10146/release.json
tag() { curl -fsSL "$REL" | jq -r --arg p "$1" '.projects[] | select(.project==$p) | .tag'; }
XNU_TAG=$(tag xnu); echo "xnu tag: $XNU_TAG"
[ -d xnu ] || git clone -q --depth 1 --branch "$XNU_TAG" https://github.com/apple-oss-distributions/xnu.git xnu
SDK=$(xcrun --sdk macosx --show-sdk-path); echo "SDK=$SDK"; xcodebuild -version; sw_vers
for t in mig migcom ctfconvert ctfmerge ctfdump; do printf '%s -> ' "$t"; xcrun --sdk macosx -find "$t" 2>&1 | head -1; done
# patch kita (bila ada): skrip *.sh dijalankan dalam xnu/, *.patch dengan git apply, urut nama
if [ -d "$ROOT/ci/xnu4903/patches" ]; then
  for f in "$ROOT"/ci/xnu4903/patches/*; do   # *.sh dijalankan dalam xnu/, *.patch via git apply
    [ -e "$f" ] || continue
    case "$f" in *.sh) echo "== skrip $f"; (cd xnu && bash "$f") ;; *.patch) echo "== patch $f"; (cd xnu && git apply --whitespace=nowarn "$f") ;; esac
  done
fi
# os/firehose_*_private.h (libkern/os/log.c, OSKext.cpp, subr_log.c) datang dari libdispatch, bukan dari SDK publik
LD_TAG=$(tag libdispatch); echo "libdispatch tag: $LD_TAG"
[ -d libdispatch ] || git clone -q --depth 1 --branch "$LD_TAG" https://github.com/apple-oss-distributions/libdispatch.git libdispatch
FAKE=$W/fakeroot/usr/local/include/kernel; mkdir -p "$FAKE/os"; cp libdispatch/os/*.h "$FAKE/os/"
# libdispatch compile dengan -DOS_FIREHOSE_SPI=1; xnu tidak, sehingga isi header (deklarasi untuk kernel) terbuang
sed -i.bak "s/^#if OS_FIREHOSE_SPI\$/#if 1/" "$FAKE"/os/firehose*_private.h; grep -n "^#if 1" "$FAKE"/os/firehose*_private.h
OBJROOT=$W/build/xnu.obj SYMROOT=$W/build/xnu.sym DSTROOT=$W/build/xnu.dst; mkdir -p "$OBJROOT" "$SYMROOT" "$DSTROOT"
COMMON=(SDKROOT=macosx ARCH_CONFIGS=ARM64 KERNEL_CONFIGS="$KERNEL_CONFIG" MACHINE_CONFIGS="$MACHINE_CONFIG" \
        OBJROOT="$OBJROOT" SYMROOT="$SYMROOT" DSTROOT="$DSTROOT" RC_DARWIN_KERNEL_VERSION=18.7.0 \
        ARCH_STRING_FOR_CURRENT_MACHINE_CONFIG=arm64 WERROR= INCFLAGS_SDK="-I$FAKE -I$SDK/usr/local/include/kernel")   # tanpa ini xnu memanggil embedded_device_map (alat internal Apple) -> '-arch ' kosong
cd xnu
echo "=== installhdrs"; make installhdrs "${COMMON[@]}" > "$W/installhdrs.log" 2>&1; echo "installhdrs rc=$?"; tail -n 15 "$W/installhdrs.log"
echo "=== build"; make -k VERBOSE=YES "${COMMON[@]}" > "$W/build.log" 2>&1; RC=$?; echo "build rc=$RC"
echo "errors: $(grep -cE 'error:' "$W/build.log")"; grep -E 'error:' "$W/build.log" | sed -E 's|^.*/work/xnu/||' | sort | uniq -c | sort -rn | head -60
for G in $(find "$OBJROOT" -name genassym.o | head -1); do echo "== $G"; head -c 2000 "$G"; echo; echo "== assym.s"; head -c 1200 "$(dirname $G)/assym.s"; done
find "$DSTROOT" "$SYMROOT" "$OBJROOT" -name 'kernel*' -type f -size +1M 2>/dev/null | head
exit $RC
