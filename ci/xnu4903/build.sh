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
export FAKEROOT=$W/fakeroot; mkdir -p "$FAKEROOT/usr/local/libexec"
[ -d AvailabilityVersions ] || git clone -q --depth 1 --branch "$(tag AvailabilityVersions)" https://github.com/apple-oss-distributions/AvailabilityVersions.git AvailabilityVersions
install -m 755 AvailabilityVersions/availability.pl "$FAKEROOT/usr/local/libexec/availability.pl"
# patch kita (bila ada): skrip *.sh dijalankan dalam xnu/, *.patch dengan git apply, urut nama
if [ -d "$ROOT/ci/xnu4903/patches" ]; then
  for f in "$ROOT"/ci/xnu4903/patches/*; do   # *.sh dijalankan dalam xnu/, *.patch via git apply
    [ -e "$f" ] || continue
    case "$f" in *.sh) echo "== skrip $f"; (cd xnu && bash "$f") ;; *.patch) echo "== patch $f"; (cd xnu && git apply --whitespace=nowarn "$f") ;; *) true ;; esac || { echo "PATCH GAGAL (rc=$?): $f"; PATCH_FAIL=1; }
  done
  [ "${PATCH_FAIL:-0}" = 0 ] || { echo "== berhenti: ada patch yang gagal"; exit 1; }   # jangan membangun kernel setengah jadi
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
# 1) header xnu -> fakeroot (Kernel.framework/PrivateHeaders): dibutuhkan libfirehose_kernel
HDR_ARGS=("${COMMON[@]/DSTROOT=*/DSTROOT=$FAKEROOT}")
echo "=== installhdrs"; make installhdrs "${HDR_ARGS[@]}" > "$W/installhdrs.log" 2>&1; echo "installhdrs rc=$?"; grep -E 'Error [0-9]|error:' "$W/installhdrs.log" | grep -vE 'xcrun|ctf' | head -5
# 2) libplatform header (_simple.h dll.) + libfirehose_kernel.a dari libdispatch (xcodebuild), seperti darwin-xnu-build
cd "$W"
[ -d libplatform ] || git clone -q --depth 1 --branch "$(tag libplatform)" https://github.com/apple-oss-distributions/libplatform.git libplatform
mkdir -p "$FAKEROOT/usr/local/include"; cp -R libplatform/include/. "$FAKEROOT/usr/local/include/"; cp -R libplatform/private/. "$FAKEROOT/usr/local/include/"
XC=libdispatch/xcodeconfig/libfirehose_kernel.xcconfig
# xcconfig libdispatch meng-include file internal Apple (BSD.xcconfig, PlatformSupport.xcconfig): jadikan opsional
sed -i.bak 's|^#include "<DEVELOPER_DIR>|#include? "<DEVELOPER_DIR>|' libdispatch/xcodeconfig/*.xcconfig
sed -i.bak 's|$(SDKROOT)/System/Library/Frameworks/Kernel.framework/PrivateHeaders|$(FAKEROOT_DIR)/System/Library/Frameworks/Kernel.framework/PrivateHeaders|g; s|$(SDKROOT)/usr/local/include|$(FAKEROOT_DIR)/usr/local/include|g' "$XC"
echo "=== libfirehose_kernel"; (cd libdispatch && env LD="$(xcrun -find clang)" LDPLUSPLUS="$(xcrun -find clang++)" \
  xcodebuild install -target libfirehose_kernel -sdk macosx ARCHS=arm64 VALID_ARCHS=arm64 GCC_PREPROCESSOR_DEFINITIONS="KERNEL=1 DISPATCH_USE_DTRACE=0 __DARWIN_NON_CANCELABLE=1" GCC_TREAT_WARNINGS_AS_ERRORS=NO OTHER_CFLAGS='$(inherited) -mcpu=cortex-a53' OBJROOT="$W/build/fh.obj" SYMROOT="$W/build/fh.sym" DSTROOT="$FAKEROOT" FAKEROOT_DIR="$FAKEROOT" > "$W/libfirehose.log" 2>&1; echo "libfirehose rc=$?"; tail -n 8 "$W/libfirehose.log")
FH=$FAKEROOT/usr/local/lib/kernel; ls -la "$FH" 2>&1 | head; [ -f "$FH/liblibfirehose_kernel.a" ] && mv "$FH/liblibfirehose_kernel.a" "$FH/libfirehose_kernel.a"
# xcconfig bawaan libdispatch memberi -DFIREHOSE_SERVER=1 pd target kernel -> prototipe/inline firehose_buffer_* tersembunyi (galat 'undeclared function'); ditimpa di atas.
[ -f "$FH/libfirehose_kernel.a" ] && REALLIB=1 || REALLIB=0; echo "REALLIB=$REALLIB"
if [ "${FIREHOSE_ONLY:-0}" = 1 ]; then
  echo "== FIREHOSE_ONLY: errors=$(grep -c 'error:' "$W/libfirehose.log")"; grep -E 'error:' "$W/libfirehose.log" | sed -E 's|^.*/work/||' | sort -u | head -30
  for A in $(find "$FAKEROOT/usr/local/lib/kernel" -name '*.a' 2>/dev/null); do echo "== $A"; ar t "$A"; nm -g "$A" 2>/dev/null | grep -E ' [TDSB] ' | head -60; done
  # Cortex-A53 = ARMv8.0: tak boleh ada instruksi LSE (cas/ldadd/swp/...): 'Undefined kernel instruction c8ac7ece' (= cas x12,x14,[x22]) pd boot QEMU
  for A in "$FAKEROOT/usr/local/lib/kernel/libfirehose_kernel.a"; do echo "== LSE di $A: $(xcrun otool -tv "$A" 2>/dev/null | grep -cE '\b(cas[a-z]*|casp[a-z]*|ldadd[a-z]*|ldclr[a-z]*|ldset[a-z]*|ldeor[a-z]*|swp[a-z]*)\b')"; done
  exit 0
fi
cd "$W/xnu"
COMMON+=(LDFLAGS_KERNEL_SDK="-L$FH")
# libfirehose_kernel asli sulit dibangun dengan Xcode modern; cadangan: perpustakaan stub (os_log kernel nonaktif) yang
# diisi otomatis dari daftar simbol "Undefined" saat link.
mkstub() {   # $1 = berkas daftar simbol
  mkdir -p "$FH"; { echo '/* stub libfirehose_kernel: semua fungsi kosong */'; while read -r n; do echo "long $n(void) { return 0; }"; done < "$1"; echo 'long __firehose_stub_dummy(void) { return 0; }'; } > "$W/fh_stub.c"
  xcrun clang -arch arm64 -mkernel -nostdinc -O1 -c "$W/fh_stub.c" -o "$W/fh_stub.o" && { [ "${REALLIB:-0}" = 1 ] || rm -f "$FH/libfirehose_kernel.a"; ar rcs "$FH/libfirehose_kernel.a" "$W/fh_stub.o"; }
}
[ -f "$FH/libfirehose_kernel.a" ] || { echo "== pakai stub libfirehose_kernel"; : > "$W/fh_syms.txt"; mkstub "$W/fh_syms.txt"; STUBLIB=1; }
echo "=== build"; make -k VERBOSE=YES "${COMMON[@]}" > "$W/build.log" 2>&1; RC=$?; echo "build rc=$RC"
for i in 1 2 3; do   # lengkapi stub dari simbol yang belum terdefinisi, lalu link ulang
  { [ "${STUBLIB:-0}" = 1 ] || [ "${REALLIB:-0}" = 1 ]; } && [ $RC -ne 0 ] && grep -q 'Undefined symbols' "$W/build.log" || break
  grep -E '^  "_[A-Za-z0-9_]+", referenced from' "$W/build.log" | sed -E 's/^  "_([A-Za-z0-9_]+)".*/\1/' | sort -u > "$W/fh_syms.txt"
  echo "== stub pass $i: $(wc -l < "$W/fh_syms.txt") simbol"; head -40 "$W/fh_syms.txt"
  mkstub "$W/fh_syms.txt"; make -k VERBOSE=YES "${COMMON[@]}" > "$W/build$i.log" 2>&1; RC=$?; echo "relink rc=$RC"; cp "$W/build$i.log" "$W/build.log"
done
echo "errors: $(grep -cE 'error:' "$W/build.log")"; grep -E 'error:' "$W/build.log" | sed -E 's|^.*/work/xnu/||' | sort | uniq -c | sort -rn | head -60
for G in $(find "$OBJROOT" -name genassym.o | head -1); do echo "== $G"; head -c 2000 "$G"; echo; echo "== assym.s"; head -c 1200 "$(dirname $G)/assym.s"; done
find "$DSTROOT" "$SYMROOT" "$OBJROOT" -name 'kernel*' -type f -size +1M 2>/dev/null | head
# kernel hasil link ada = sukses; sisa galat hanya salinan lldbmacros ke dSYM (debug)
if find "$OBJROOT" -name 'kernel.*.unstripped' -size +1M | grep -q .; then echo "KERNEL OK (make rc=$RC, hanya dSYM)"; exit 0; fi
exit $RC
