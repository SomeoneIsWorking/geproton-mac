#!/bin/bash
# Install the built Wine as a self-contained runner in dist/<name>: bin/wine (wrapper), bin/wine.real,
# bin/wineserver, lib/wine/..., and the x86_64 host libraries (gnutls, freetype, ...) in lib/.
# Debug info is stripped; stripped Mach-O files are re-signed ad hoc (as the linker signed them).
# DXMT (DirectDraw and D3D9/10/11 on Metal, dxmt/BUILD) is added with scripts/add-dxmt.sh; NO_DXMT=1 skips it.
# Usage: scripts/package-runner.sh [name]   (default GE-Proton11-12-macos-x86_64)
set -eu
case "${1:-}" in -h|--help) sed -n 2,6p "$0" | sed 's/^# \{0,1\}//'; exit 0;; esac
. "$(dirname "$0")/env.sh"
NAME=${1:-GE-Proton11-12-macos-x86_64}
D=$BUILD_ROOT/dist/$NAME
LLVM=/opt/homebrew/opt/llvm/bin
rm -rf "$D"; mkdir -p "$D"
cd "$BUILD_ROOT/build/wine"
PATH=/opt/homebrew/opt/lld/bin:$PATH:$LLVM arch -x86_64 make install-lib prefix="$D" > "$BUILD_ROOT/build/package.log" 2>&1
cp -a "$BUILD_ROOT"/build/deps/lib/*.dylib "$D/lib/"
find "$D/lib/wine" -name '*.dll' -o -name '*.exe' -o -name '*.drv' -o -name '*.sys' -o -name '*.ocx' -o -name '*.cpl' -o -name '*.acm' -o -name '*.tlb' -o -name '*.ax' -o -name '*.ds' -o -name '*.msstyles' | while read -r f; do
  file -b "$f" | grep -q 'PE32' && "$LLVM/llvm-strip" --strip-debug "$f" 2>/dev/null || true
done
"$ROOT/scripts/make-relocatable.sh" "$D"
echo "$NAME" > "$D/version"
[ -n "${NO_DXMT:-}" ] || "$ROOT/scripts/add-dxmt.sh" "$D"
"$ROOT/scripts/add-licenses.sh" "$D"
[ -n "${NO_FNA:-}" ] || "$ROOT/scripts/add-fna.sh" "$D"
du -sh "$D"
