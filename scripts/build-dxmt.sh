#!/bin/bash
# Build DXMT (D3D9/10/11 on Metal) on this Mac from a checkout of the fork, d3d9 front end included,
# against the runner's own Wine build (build/wine: winecrt0, ntdll, dbghelp, winebuild, winemac.so).
# LLVM 15.0.7 for x86_64 Darwin (DXMT's shader compiler links it) is built once from the llvmorg-15.0.7
# tag into build/toolchains/llvm-15.0.7-x86_64, with the settings of DXMT's own CI.
# The result is dist/dxmt-dl/dxmt-local-<short sha>[-dirty], laid out like the CI release, for
# scripts/add-dxmt.sh <runner> <that dir>. With --record the checkout must be clean and its commit
# pushed; that commit is built from a copy in $BUILD_ROOT/src/dxmt (so no home folder is compiled
# in, which is checked), and the build is recorded in dxmt/BUILD as the runner's DXMT (add-dxmt.sh's
# default).
# Needs Xcode, mingw-w64, cmake, ninja and uv.
# Usage: scripts/build-dxmt.sh [--record] <dxmt-checkout>
set -eu
case "${1:-}" in -h|--help|"") sed -n 2,12p "$0" | sed 's/^# //'; exit 0;; esac
. "$(dirname "$0")/env.sh"
RECORD=; [ "$1" != --record ] || { RECORD=1; shift; }
SRC=$(cd "$1" && pwd)
LLVM_TAG=llvmorg-15.0.7
LLVM_COMMIT=8dfdcc7b7bf66834a761bd8de445840ef68e4d1a
LLVM=$BUILD_ROOT/build/toolchains/llvm-15.0.7-x86_64
WINE_BUILD=$BUILD_ROOT/build/wine
MESON=(uv tool run --from meson==1.10.0 meson)
for tool in cmake ninja uv x86_64-w64-mingw32-gcc i686-w64-mingw32-gcc; do
  command -v $tool >/dev/null || { echo "missing $tool: brew install cmake ninja uv mingw-w64" >&2; exit 1; }
done
xcrun -sdk macosx metal --version >/dev/null 2>&1 ||
  { echo "missing Xcode's Metal shader compiler: xcodebuild -runFirstLaunch && xcodebuild -downloadComponent MetalToolchain" >&2; exit 1; }
[ -x "$WINE_BUILD/tools/winebuild/winebuild" ] || { echo "no Wine build in $WINE_BUILD: run scripts/build-wine.sh" >&2; exit 1; }

if [ ! -f "$LLVM/.done" ]; then
  L=$BUILD_ROOT/src/llvm-project
  if [ ! -d "$L/.git" ]; then
    git clone --depth 1 --filter=blob:none --sparse --branch "$LLVM_TAG" https://github.com/llvm/llvm-project.git "$L"
    git -C "$L" sparse-checkout set llvm cmake third-party
  fi
  [ "$(git -C "$L" rev-parse HEAD)" = "$LLVM_COMMIT" ] || { echo "$L is not $LLVM_TAG ($LLVM_COMMIT)" >&2; exit 1; }
  B=$BUILD_ROOT/build/llvm-15-x86_64
  cmake -B "$B" -S "$L/llvm" -G Ninja \
    -DCMAKE_INSTALL_PREFIX="$LLVM" -DCMAKE_OSX_ARCHITECTURES=x86_64 -DLLVM_HOST_TRIPLE=x86_64-apple-darwin \
    -DLLVM_ENABLE_ASSERTIONS=On -DLLVM_ENABLE_ZSTD=Off -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_CXX_FLAGS="-D_LIBCPP_KEEP_TRANSITIVE_INCLUDES_LLVM23" -DLLVM_TARGETS_TO_BUILD="" \
    -DLLVM_BUILD_TOOLS=Off -DLLVM_INCLUDE_BENCHMARKS=Off -DLLVM_INCLUDE_TESTS=Off -DLLVM_INCLUDE_EXAMPLES=Off \
    -DBUG_REPORT_URL="https://github.com/3Shain/dxmt" -DPACKAGE_VENDOR="DXMT" \
    -DLLVM_VERSION_PRINTER_SHOW_HOST_TARGET_INFO=Off
  cmake --build "$B"
  cmake --install "$B"
  touch "$LLVM/.done"
  # the installed libraries are all DXMT needs; the build tree and sources are several GB
  rm -rf "${B:?}" "${L:?}"
fi

git -C "$SRC" submodule update --init --depth 1
sha=$(git -C "$SRC" rev-parse HEAD)
repo=$(git -C "$SRC" remote get-url origin | sed -E 's#^(https://github.com/|git@github.com:)##; s#\.git$##')
name=dxmt-local-$(echo "$sha" | cut -c1-7)
[ -z "$(git -C "$SRC" status --porcelain --untracked-files=no)" ] || name=$name-dirty
if [ -n "$RECORD" ]; then
  [ "${name%-dirty}" = "$name" ] || { echo "$SRC has local changes; --record builds only a commit" >&2; exit 1; }
  [ -n "$(git -C "$SRC" branch -r --contains "$sha")" ] || { echo "$sha isn't pushed; --record builds only a pushed commit" >&2; exit 1; }
fi
O=$BUILD_ROOT/build/dxmt
if [ -n "$RECORD" ]; then
  # the release build: the commit itself, from a tree on the build volume
  R=$BUILD_ROOT/src/dxmt
  [ -d "$R/.git" ] || git clone --no-checkout "https://github.com/$repo.git" "$R"
  git -C "$R" fetch --quiet "$SRC" "$sha"
  git -C "$R" checkout --quiet --force --detach "$sha"
  git -C "$R" submodule update --init --depth 1
  SRC=$R
  O=$BUILD_ROOT/build/dxmt-record
fi
OPTS=(-Denable_d3d9=true -Dwine_build_path="$WINE_BUILD" --buildtype release --prefix "$O/install" --strip)
cd "$SRC"
[ -f "$O/build64/build.ninja" ] || "${MESON[@]}" setup --cross-file build-win64.txt -Denable_nvapi=true \
  -Denable_nvngx=true -Dnative_llvm_path="$LLVM" "${OPTS[@]}" "$O/build64"
[ -f "$O/build32/build.ninja" ] || "${MESON[@]}" setup --cross-file build-win32.txt "${OPTS[@]}" "$O/build32"
rm -rf "${O:?}/install"
"${MESON[@]}" install -C "$O/build64"
"${MESON[@]}" install -C "$O/build32"

D=$BUILD_ROOT/dist/dxmt-dl/$name
rm -rf "${D:?}"; mkdir -p "$D"
cp -R "$O/install/." "$D/"
echo "$repo $sha$([ "${name%-dirty}" = "$name" ] || echo " with local changes")" > "$D/SOURCE"
(cd "$D" && find . -type f ! -name SHA256SUMS | sort | xargs shasum -a 256 > SHA256SUMS)
echo "built $D"
if [ -n "$RECORD" ]; then
  "$ROOT/scripts/check-paths.py" "$D" "$(id -un)" || { echo "$D names a home folder; not recorded" >&2; exit 1; }
  {
    echo "# DXMT build in use (scripts/build-dxmt.sh --record on this Mac; scripts/add-dxmt.sh installs it)"
    echo "source: $repo $sha"
    echo "build: $name"
    echo
    echo "# SHA256SUMS of the build"
    cat "$D/SHA256SUMS"
  } > "$ROOT/dxmt/BUILD"
  echo "recorded $name in dxmt/BUILD"
fi
