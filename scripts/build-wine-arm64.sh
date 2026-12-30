#!/bin/bash
# Build a native arm64 Wine for macOS with FEX as its x86-64 dynamic recompiler, for 64-bit Windows programs
# without Apple's restricted entitlement (docs/plans/0007-arm64-fex.md): the pins in arm64.pin. Wine's build signs
# its loader ad hoc, with only the x18 entitlement. Normally run on a hosted Mac by .github/workflows/wine-arm64.yml.
# DXMT (dxmt/BUILD-arm64), OpenGL on Metal (add-opengl.sh), FNA (fna.pin), the host libraries of build-deps.sh and the licences are put in too.
# Needs Homebrew's llvm, lld, bison, flex and autoconf, cmake and ninja, what build-fna.sh needs, and macOS 26.4 or later.
# Result: $BUILD_ROOT/dist/wine-arm64/ (bin/wine runs from wherever the folder is put), and
# $BUILD_ROOT/dist/wine-arm64-sdk/, the few files DXMT links against.
# Usage: scripts/build-wine-arm64.sh
set -euo pipefail
case "${1:-}" in -h|--help) sed -n 2,9p "$0" | sed 's/^# \{0,1\}//'; exit 0;; esac
. "$(dirname "$0")/env.sh"
pin() { sed -n "s/^$1: //p" "$ROOT/arm64.pin"; }
W=$BUILD_ROOT/src/wine-arm64
F=$BUILD_ROOT/src/fex
B=$BUILD_ROOT/build/wine-arm64
D=$BUILD_ROOT/dist/wine-arm64
BREW=$(brew --prefix)
JOBS=$(sysctl -n hw.ncpu)
mkdir -p "$BUILD_ROOT/src" "$BUILD_ROOT/build" "$BUILD_ROOT/toolchains" "$BUILD_ROOT/dist"

checkout() { # folder, repository, commit
  [ -d "$1/.git" ] || git init -q "$1"
  git -C "$1" cat-file -e "$3^{commit}" 2>/dev/null || git -C "$1" fetch -q --depth 1 "$2" "$3"
  git -C "$1" checkout -qf --detach "$3"
}
checkout "$W" "https://github.com/$(pin wine-repo).git" "$(pin wine)"
checkout "$F" "https://github.com/$(pin fex-repo).git" "$(pin fex)"
git -C "$F" submodule update --init --depth 1 External/vixl Source/Common/cpp-optparse External/fmt \
  External/xxhash External/Catch2 External/tracy External/range-v3 External/zydis External/unordered_dense \
  External/rpmalloc External/jemalloc_glibc External/drm-headers External/Vulkan-Headers

# llvm-mingw: FEX's DLLs are C++ and need a mingw C++ runtime, which Homebrew's LLVM lacks.
M=$BUILD_ROOT/toolchains/$(pin llvm-mingw)
"$ROOT/scripts/get-llvm-mingw.sh" "$M"

export PATH=$BREW/opt/lld/bin:$BREW/opt/bison/bin:$BREW/opt/flex/bin:$PATH:$BREW/opt/llvm/bin
"$ROOT/scripts/build-deps.sh" arm64 > "$BUILD_ROOT/build/deps-arm64.log" 2>&1 || { tail -30 "$BUILD_ROOT/build/deps-arm64.log"; exit 1; }
DEPS=$BUILD_ROOT/build/deps-arm64
export PKG_CONFIG_LIBDIR=$DEPS/lib/pkgconfig PKG_CONFIG_PATH=
DEFS="-DWINE_HIGH_USER_SHARED_DATA -DWINE_WOW64_BASE=0x7000000000"
mkdir -p "$B"
# x86_64_CC too: the arm64ec ntdll holds one x86-64 file, which GCC's assembler rejects.
if [ ! -f "$B/Makefile" ]; then
  (cd "$B" && "$W/configure" --prefix="$D" --enable-archs=i386,arm64ec,aarch64 --with-mingw \
    aarch64_CC="${CCACHE:-} $BREW/opt/llvm/bin/clang" arm64ec_CC="${CCACHE:-} $BREW/opt/llvm/bin/clang" \
    x86_64_CC="${CCACHE:-} $BREW/opt/llvm/bin/clang" i386_CC="${CCACHE:-} $BREW/opt/llvm/bin/clang" \
    --disable-tests --without-x --with-freetype --with-gnutls --with-ffmpeg --with-vulkan --without-gstreamer \
    --without-sdl --without-opencl --without-pcap --without-krb5 --without-cups \
    CC="${CCACHE:-} /usr/bin/clang" CXX="${CCACHE:-} /usr/bin/clang++" CPPFLAGS="$DEFS -I$DEPS/include" LDFLAGS="-L$DEPS/lib" \
    CFLAGS="-g -O2 $PREFIX_MAP" CROSSCFLAGS="-g -O2 $DEFS $PREFIX_MAP" > configure.log 2>&1) ||
    { tail -30 "$B/configure.log"; exit 1; }
fi
make -C "$B" -j"$JOBS" > "$B/make.log" 2>&1 || { grep -E '[Ee]rror: |\*\*\*' "$B/make.log" | head -40; exit 1; }
rm -rf "${D:?}"
make -C "$B" install > "$B/install.log" 2>&1 || { tail -30 "$B/install.log"; exit 1; }

export PATH=$M/bin:$PATH
# The recompiler for 64-bit programs is an ARM64EC DLL, the one for 32-bit programs a plain arm64 one.
for triple in arm64ec-w64-mingw32 aarch64-w64-mingw32; do
  cmake -S "$F" -B "$BUILD_ROOT/build/fex-$triple" -G Ninja -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_TOOLCHAIN_FILE="$F/Data/CMake/toolchain_mingw.cmake" -DMINGW_TRIPLE=$triple \
    -DCMAKE_INSTALL_PREFIX="$D" -DCMAKE_INSTALL_LIBDIR=lib/wine/aarch64-windows \
    -DCMAKE_C_FLAGS="$PREFIX_MAP" -DCMAKE_CXX_FLAGS="$PREFIX_MAP" \
    -DENABLE_LTO=False -DENABLE_ASSERTIONS=False -DENABLE_JEMALLOC_GLIBC_ALLOC=False -DBUILD_TESTING=False \
    -DTUNE_ARCH=generic -DTUNE_CPU=none -DRANGES_NATIVE=OFF
  cmake --build "$BUILD_ROOT/build/fex-$triple"
  cmake --install "$BUILD_ROOT/build/fex-$triple" > /dev/null
done
cmake -S "$F/Source/Windows/UnixLib" -B "$BUILD_ROOT/build/fex-unixlib" -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_C_COMPILER=/usr/bin/clang -DCMAKE_CXX_COMPILER=/usr/bin/clang++ \
  -DCMAKE_INSTALL_PREFIX="$D" -DCMAKE_INSTALL_LIBDIR=lib/wine/aarch64-unix
cmake --build "$BUILD_ROOT/build/fex-unixlib"
cmake --install "$BUILD_ROOT/build/fex-unixlib" > /dev/null
# Wine loads its recompilers under these names.
rm -f "$D/lib/wine/aarch64-windows/xtajit64.dll" "$D/lib/wine/aarch64-windows/xtajit.dll"
cp "$D/lib/wine/aarch64-windows/libarm64ecfex.dll" "$D/lib/wine/aarch64-windows/xtajit64.dll"
cp "$D/lib/wine/aarch64-windows/libwow64fex.dll" "$D/lib/wine/aarch64-windows/xtajit.dll"

find "$D"/lib/wine/{aarch64,i386}-windows -type f \( -name '*.dll' -o -name '*.exe' -o -name '*.drv' -o -name '*.sys' \) \
  -exec "$BREW/opt/llvm/bin/llvm-strip" --strip-debug {} \; 2>/dev/null || true
# What scripts/build-dxmt.sh links an arm64 DXMT against.
K=$BUILD_ROOT/dist/wine-arm64-sdk
rm -rf "${K:?}"; mkdir -p "$K/bin" "$K"/lib/wine/{aarch64-windows,i386-windows,aarch64-unix}
cp "$D/bin/winebuild" "$K/bin/"
for a in aarch64-windows i386-windows; do cp "$D"/lib/wine/$a/lib{winecrt0,ntdll,dbghelp}.a "$K/lib/wine/$a/"; done
cp "$D"/lib/wine/aarch64-unix/{winemac,ntdll}.so "$K/lib/wine/aarch64-unix/"
rm -rf "$D/include" "$D/share/man"
find "$D" -name '*.a' -delete
cp -a "$DEPS"/lib/*.dylib "$D/lib/"
"$ROOT/scripts/make-relocatable.sh" "$D"
"$ROOT/scripts/add-dxmt.sh" "$D"
"$ROOT/scripts/add-opengl.sh" "$D"
"$ROOT/scripts/add-licenses.sh" "$D"
"$ROOT/scripts/add-fna.sh" "$D"
cp "$ROOT/arm64.pin" "$D/SOURCE"
du -sh "$D"
