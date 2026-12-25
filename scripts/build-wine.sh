#!/bin/bash
# Configure and build GE-Proton's Wine for macOS: x86_64 host (runs under Rosetta 2), new WoW64
# (i386 + x86_64 PE via Homebrew clang/lld), winemac.drv. Needs scripts/prep-wine.sh and build-deps.sh first.
# CCACHE=ccache compiles through it.
# Usage: scripts/build-wine.sh [configure]   (logs: build/wine/configure.log, build/wine/make.log)
case "${1:-}" in -h|--help) sed -n "2,5p" "$0" | sed "s/^# \{0,1\}//"; exit 0;; esac
set -eu
. "$(dirname "$0")/env.sh"
# WINE_SRC / WINE_BUILD pick another tree (e.g. upstream Wine for comparison); WINE_NODEBUG=1 drops debug info.
SRC=${WINE_SRC:-$BUILD_ROOT/src/wine}
B=${WINE_BUILD:-$BUILD_ROOT/build/wine}
DEPS=$BUILD_ROOT/build/deps
OPT="-gline-tables-only -O2"; [ -z "${WINE_NODEBUG:-}" ] || OPT=-O2
mkdir -p "$B"; cd "$B"
LLVM=/opt/homebrew/opt/llvm/bin
# llvm/bin goes last so Apple's clang stays the host compiler; winebuild finds llvm-dlltool there.
export PATH=/opt/homebrew/opt/lld/bin:/opt/homebrew/opt/bison/bin:/opt/homebrew/opt/flex/bin:$PATH:$LLVM
export PKG_CONFIG_LIBDIR=$DEPS/lib/pkgconfig PKG_CONFIG_PATH=
export MACOSX_DEPLOYMENT_TARGET=11.0
if [ "${1:-}" = configure ] || [ ! -f Makefile ]; then
  # pipe2 is in Xcode 27's macOS 27 SDK but not in macOS 26: configure links against the SDK, so it found
  # it, and the weak import was null at run time (wine crashed in init_thread_pipe). It's passed as an
  # argument, not set in the environment, so config.status keeps it when make reruns configure after
  # prep-wine.sh checks out a new pin.
  arch -x86_64 "$SRC/configure" ac_cv_func_pipe2=no --enable-archs=i386,x86_64 --disable-tests \
    --without-x --without-wayland --without-oss --without-alsa --without-pulse --without-udev \
    --without-gstreamer --with-ffmpeg --without-sdl --without-capi --without-v4l2 --without-pcap \
    --with-freetype --with-gnutls --with-coreaudio --with-vulkan --disable-loader64 --disable-wineopenxr \
    CC="${CCACHE:-} clang -arch x86_64" CPPFLAGS="-I$DEPS/include" LDFLAGS="-L$DEPS/lib -Wl,-rpath,@loader_path/../../deps" \
    x86_64_CC="${CCACHE:-} $LLVM/clang" i386_CC="${CCACHE:-} $LLVM/clang" CFLAGS="$OPT $PREFIX_MAP" CROSSCFLAGS="$OPT $PREFIX_MAP" > configure.log 2>&1 || { tail -20 configure.log; exit 1; }
  grep -A40 '^configure: Finished' configure.log | head -40 || true
fi
arch -x86_64 make -k -j8 > make.log 2>&1 && "$ROOT/scripts/check-weak-imports.sh" "$B" && echo "build ok" || { echo "build FAILED:"; grep -E '(error|Error) ' make.log | grep -v 'Error 1$' | sort -u | head -40; grep -E 'make: \*\*\*' make.log | sort -u | head -20; exit 1; }
