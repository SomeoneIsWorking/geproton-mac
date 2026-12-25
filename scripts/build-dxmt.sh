#!/bin/bash
# Build one pushed commit of the DXMT fork (DirectDraw and D3D8/9/10/11 on Metal) into
# $BUILD_ROOT/dist/dxmt-dl/dxmt-<short sha>-arm64/ with SOURCE, TOOLCHAIN and SHA256SUMS: ARM64X DLLs, which arm64 and
# x86-64 programs load, and 32-bit ones.
# Needs a full Xcode (the `metal` compiler), cmake, ninja and uv, so it normally runs
# on a hosted Mac through .github/workflows/dxmt.yml, which scripts/release-dxmt.sh starts.
# LLVM 15.0.7 (DXMT's shader compiler links it) and the Wine libraries DXMT links (named in
# arm64.pin) go into $BUILD_ROOT/toolchains/ once; --toolchains does only that.
# BUILD_ROOT must be outside any home folder: the build fails if a file in it names one.
# Usage: scripts/build-dxmt.sh --toolchains | <full 40-character commit>
set -euo pipefail
case "${1:-}" in -h|--help|"") sed -n 2,10p "$0" | sed 's/^# \{0,1\}//'; exit 0;; esac
. "$(dirname "$0")/env.sh"
sha=$1
[ "$sha" = --toolchains ] || [[ $sha =~ ^[0-9a-f]{40}$ ]] || { echo "not a full commit id: $sha" >&2; exit 1; }
pin() { sed -n "s/^$1: //p" "$ROOT/arm64.pin"; }
WINE_URL=https://github.com/SomeoneIsWorking/geproton-mac/releases/download/$(pin wine-release)/wine-arm64-sdk.tar.gz
WINE_SHA256=$(pin wine-sdk-sha256)
WINE=$BUILD_ROOT/toolchains/$(pin wine-release)-sdk
TOOLS="cmake ninja uv"
REPO=SomeoneIsWorking/dxmt
LLVM_TAG=llvmorg-15.0.7
LLVM_COMMIT=8dfdcc7b7bf66834a761bd8de445840ef68e4d1a
LLVM=$BUILD_ROOT/toolchains/llvm-15.0.7-arm64
MESON=(uv tool run --from meson==1.10.0 meson)
for tool in $TOOLS; do
  command -v $tool >/dev/null || { echo "missing $tool: brew install cmake ninja uv" >&2; exit 1; }
done
xcrun -sdk macosx metal --version >/dev/null 2>&1 ||
  { echo "no Metal shader compiler here (it needs a full Xcode): use scripts/release-dxmt.sh" >&2; exit 1; }
mkdir -p "$BUILD_ROOT/toolchains" "$BUILD_ROOT/src" "$BUILD_ROOT/build"

if [ ! -f "$WINE/.done" ]; then
  mkdir -p "$WINE"
  curl -fsSL --retry 3 "$WINE_URL" -o "$BUILD_ROOT/build/wine.tar.gz"
  echo "$WINE_SHA256  $BUILD_ROOT/build/wine.tar.gz" | shasum -a 256 -c -
  tar -xzf "$BUILD_ROOT/build/wine.tar.gz" -C "$WINE" --strip-components=1
  rm "$BUILD_ROOT/build/wine.tar.gz"
  touch "$WINE/.done"
fi

if [ ! -f "$LLVM/.done" ]; then
  L=$BUILD_ROOT/src/llvm-project
  B=$BUILD_ROOT/build/llvm-15-arm64
  if [ ! -d "$L/.git" ]; then
    git clone --depth 1 --filter=blob:none --sparse --branch "$LLVM_TAG" https://github.com/llvm/llvm-project.git "$L"
    git -C "$L" sparse-checkout set llvm cmake third-party
  fi
  [ "$(git -C "$L" rev-parse HEAD)" = "$LLVM_COMMIT" ] || { echo "$L is not $LLVM_TAG ($LLVM_COMMIT)" >&2; exit 1; }
  cmake -B "$B" -S "$L/llvm" -G Ninja \
    -DCMAKE_INSTALL_PREFIX="$LLVM" -DCMAKE_OSX_ARCHITECTURES=arm64 -DLLVM_HOST_TRIPLE=arm64-apple-darwin \
    -DLLVM_ENABLE_ASSERTIONS=On -DLLVM_ENABLE_ZSTD=Off -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_CXX_FLAGS="-D_LIBCPP_KEEP_TRANSITIVE_INCLUDES_LLVM23 $PREFIX_MAP" -DLLVM_TARGETS_TO_BUILD="" \
    -DLLVM_BUILD_TOOLS=Off -DLLVM_INCLUDE_BENCHMARKS=Off -DLLVM_INCLUDE_TESTS=Off -DLLVM_INCLUDE_EXAMPLES=Off \
    -DBUG_REPORT_URL="https://github.com/3Shain/dxmt" -DPACKAGE_VENDOR="DXMT" \
    -DLLVM_VERSION_PRINTER_SHOW_HOST_TARGET_INFO=Off
  cmake --build "$B"
  cmake --install "$B"
  touch "$LLVM/.done"
  rm -rf "${B:?}" "${L:?}"
fi
M=$BUILD_ROOT/toolchains/$(pin llvm-mingw)
"$ROOT/scripts/get-llvm-mingw.sh" "$M"
export PATH=$M/bin:$PATH
[ "$sha" != --toolchains ] || exit 0

S=$BUILD_ROOT/src/dxmt
O=$BUILD_ROOT/build/dxmt
[ -d "$S/.git" ] || git clone --filter=blob:none --no-checkout "https://github.com/$REPO.git" "$S"
git -C "$S" fetch --quiet origin "$sha"
git -C "$S" checkout --quiet --force --detach "$sha"
git -C "$S" submodule update --init --depth 1
rm -rf "${O:?}"
OPTS=(-Denable_d3d9=true -Dwine_install_path="$WINE" --buildtype release --prefix "$O/install" --strip)
"${MESON[@]}" setup --cross-file "$S/build-arm64ec.txt" -Dnative_llvm_path="$LLVM" "${OPTS[@]}" "$O/build64" "$S"
"${MESON[@]}" setup --cross-file "$S/build-win32.txt" "${OPTS[@]}" "$O/build32" "$S"
"${MESON[@]}" install -C "$O/build64"
"${MESON[@]}" install -C "$O/build32"

D=$BUILD_ROOT/dist/dxmt-dl/dxmt-${sha:0:7}-arm64
rm -rf "${D:?}"; mkdir -p "$D"
cp -R "$O/install/." "$D/"
echo "$REPO $sha" > "$D/SOURCE"
{
  arm64ec-w64-mingw32-gcc --version | sed -n 1p
  xcodebuild -version | paste -sd ' ' -
  echo "macOS SDK $(xcrun -sdk macosx --show-sdk-version)"
} > "$D/TOOLCHAIN"
find "$D" -type f ! -name SHA256SUMS | sort | xargs shasum -a 256 | sed "s#  $D/#  ./#" > "$BUILD_ROOT/build/sums"
mv "$BUILD_ROOT/build/sums" "$D/SHA256SUMS"
# the hosted account is called "runner", an ordinary word in these files, so only home paths are looked for
"$ROOT/scripts/check-paths.py" "$D" /Users/
echo "built $D"
