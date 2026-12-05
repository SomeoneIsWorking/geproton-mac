#!/bin/bash
# Build a native arm64 Wine for macOS (no emulator yet) in build/wine-arm64, for docs/arm64-x18.md.
# KUSER_SHARED_DATA moves above 4 GB (WINE_USER_SHARED_DATA): arm64 macOS maps nothing below 4 GB.
# The TEB lives in pthread key 500 (WINE_TEB_TSD_SLOT), not x18: macOS zeroes x18 on context switches.
# Usage: scripts/build-wine-arm64.sh [configure]   (logs: build/wine-arm64/configure.log, make.log)
set -eu
case "${1:-}" in -h|--help) sed -n 2,4p "$0" | sed 's/^# \{0,1\}//'; exit 0;; esac
. "$(dirname "$0")/env.sh"
SRC=$BUILD_ROOT/src/wine
LLVM=/opt/homebrew/opt/llvm/bin
export PATH=/opt/homebrew/opt/bison/bin:/opt/homebrew/opt/flex/bin:/opt/homebrew/opt/lld/bin:$PATH:$LLVM
SHARED="-DWINE_USER_SHARED_DATA=0x7f007ffe0000 -DWINE_TEB_TSD_SLOT=500"
mkdir -p "$BUILD_ROOT/build/wine-arm64" && cd "$BUILD_ROOT/build/wine-arm64"
if [ "${1:-}" = configure ] || [ ! -f Makefile ]; then
  "$SRC/configure" --enable-archs=aarch64 --disable-tests \
    --without-x --without-wayland --without-oss --without-alsa --without-pulse --without-udev \
    --without-ffmpeg --without-sdl --without-capi --without-v4l2 --without-pcap \
    --without-freetype --without-gnutls --with-coreaudio --without-vulkan --disable-winedmo --disable-wineopenxr \
    CC=clang aarch64_CC=$LLVM/clang CFLAGS="-g -O2 $SHARED" CROSSCFLAGS="-g -O2 $SHARED" > configure.log 2>&1 \
    || { tail -20 configure.log; exit 1; }
fi
make -j8 > make.log 2>&1 || { grep -E "error:|\*\*\*" make.log | head -20; exit 1; }
echo "build ok: $BUILD_ROOT/build/wine-arm64/wine"
