#!/bin/bash
# Build WineMetalGL (OpenGL 1.0 to 4.6 on Metal, pinned in arm64.pin) and put it into an arm64 runner's
# lib/winemetalgl/, with its licences. 32-bit programs always get it, since Wine's own OpenGL has no context for them
# on arm64 macOS. 64-bit programs get Wine's, on macOS's OpenGL, unless WINEDLLPATH_PREPEND names lib/winemetalgl
# (a stable interface for openSU: tell it before changing it).
# Needs cmake, ninja, and the Wine source and llvm-mingw that build-wine-arm64.sh fetches into $BUILD_ROOT.
# Usage: scripts/add-opengl.sh <runner-dir>
set -euo pipefail
case "${1:-}" in -h|--help|"") sed -n 2,7p "$0" | sed 's/^# \{0,1\}//'; exit 0;; esac
. "$(dirname "$0")/env.sh"
pin() { sed -n "s/^$1: //p" "$ROOT/arm64.pin"; }
R=$1
G=$BUILD_ROOT/src/winemetalgl
sha=$(pin opengl)
[ -d "$R/lib/wine/aarch64-windows" ] || { echo "not an arm64 runner: $R" >&2; exit 1; }
M=$BUILD_ROOT/toolchains/$(pin llvm-mingw)
"$ROOT/scripts/get-llvm-mingw.sh" "$M"

# The repository also holds programs for single games, which are neither fetched nor used.
[ -d "$G/.git" ] || { git init -q "$G"; git -C "$G" remote add origin "https://github.com/$(pin opengl-repo).git"; }
git -C "$G" sparse-checkout set --no-cone /CMakeLists.txt /LICENSE /LICENSES /include /scripts /src /tests /third_party /tools /vendor
git -C "$G" cat-file -e "$sha^{commit}" 2>/dev/null || git -C "$G" fetch -q --depth 1 --filter=blob:none origin "$sha"
git -C "$G" checkout -qf --detach "$sha"

LOG=$BUILD_ROOT/build/opengl.log; mkdir -p "$BUILD_ROOT/build"; : > "$LOG"
B=$G/build/arm64-release
{ cmake -S "$G" -B "$B" -G Ninja -DWMGL_HOST_ONLY=ON -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES=arm64 \
    ${CCACHE:+-DCMAKE_C_COMPILER_LAUNCHER=$CCACHE -DCMAKE_CXX_COMPILER_LAUNCHER=$CCACHE -DCMAKE_OBJCXX_COMPILER_LAUNCHER=$CCACHE} \
    -DCMAKE_C_FLAGS="$PREFIX_MAP" -DCMAKE_CXX_FLAGS="$PREFIX_MAP" -DCMAKE_OBJCXX_FLAGS="$PREFIX_MAP" &&
  cmake --build "$B" --target winemetalgl_core &&
  PATH=$M/bin:$PATH sh "$G/scripts/build-wine-module-arm64.sh" "$BUILD_ROOT/src/wine-arm64"; } >> "$LOG" 2>&1 ||
  { tail -30 "$LOG"; exit 1; }

rm -rf "${R:?}/lib/winemetalgl"
cp -R "$G/build/wine-module-arm64/runner" "$R/lib/winemetalgl"
# The 32-bit default, among Wine's own libraries.
cp "$G/build/wine-module-arm64/runner32/i386-windows/"*.dll "$R/lib/wine/i386-windows/"
cp "$G/build/wine-module-arm64/runner32/aarch64-unix/winemetalgl.so" "$R/lib/wine/aarch64-unix/"
ln -sf ../../winemetalgl/aarch64-unix/libwinemetalgl.dylib "$R/lib/wine/aarch64-unix/libwinemetalgl.dylib"
strip -x "$R/lib/winemetalgl/aarch64-unix/"* "$R/lib/wine/aarch64-unix/winemetalgl.so"
codesign -f -s - "$R/lib/winemetalgl/aarch64-unix/"* "$R/lib/wine/aarch64-unix/winemetalgl.so" 2>> "$LOG"
# a newer wine.inf makes Wine add the new library to prefixes made before
if [ -f "$R/share/wine/wine.inf" ]; then touch "$R/share/wine/wine.inf"; fi
L=$R/share/licenses; mkdir -p "$L"
cp "$G/LICENSE" "$L/WineMetalGL-LGPL-3.0.txt"
for f in GPL-3.0 SPIRV-Cross-Apache-2.0 glslang tessellator-MIT; do cp "$G/LICENSES/$f.txt" "$L/WineMetalGL-$f.txt"; done
du -sh "$R/lib/winemetalgl"
