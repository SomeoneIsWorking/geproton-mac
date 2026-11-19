#!/bin/bash
# Install the built Wine as a self-contained runner in dist/<name>: bin/wine (wrapper), bin/wine.real,
# bin/wineserver, lib/wine/..., and the x86_64 host libraries (gnutls, freetype, ...) in lib/.
# Debug info is stripped; stripped Mach-O files are re-signed ad hoc (as the linker signed them).
# DXMT (D3D10/11 on Metal, the build named in dxmt/BUILD) is added with scripts/add-dxmt.sh; NO_DXMT=1 skips it.
# Usage: scripts/package-runner.sh [name]   (default GE-Proton11-12-macos-x86_64)
set -eu
case "${1:-}" in -h|--help) sed -n 2,6p "$0" | sed 's/^# \{0,1\}//'; exit 0;; esac
ROOT=$(cd "$(dirname "$0")/.." && pwd)
NAME=${1:-GE-Proton11-12-macos-x86_64}
D=$ROOT/dist/$NAME
LLVM=/opt/homebrew/opt/llvm/bin
rm -rf "$D"; mkdir -p "$D"
cd "$ROOT/build/wine"
PATH=/opt/homebrew/opt/lld/bin:$PATH:$LLVM arch -x86_64 make install-lib prefix="$D" > "$ROOT/build/package.log" 2>&1
cp -a "$ROOT"/build/deps/lib/*.dylib "$D/lib/"
mkdir -p "$D/share/licenses" && cp "$ROOT/build/deps/MoltenVK-LICENSE" "$D/share/licenses/MoltenVK.txt"   # Apache-2.0
find "$D/lib/wine" -name '*.dll' -o -name '*.exe' -o -name '*.drv' -o -name '*.sys' -o -name '*.ocx' -o -name '*.cpl' -o -name '*.acm' -o -name '*.tlb' -o -name '*.ax' -o -name '*.ds' -o -name '*.msstyles' | while read -r f; do
  file -b "$f" | grep -q 'PE32' && "$LLVM/llvm-strip" --strip-debug "$f" 2>/dev/null || true
done
find "$D/bin" "$D/lib" -type f \( -name '*.so' -o -name '*.dylib' -o -perm -u+x \) | while read -r f; do
  file -b "$f" | grep -q 'Mach-O' || continue
  strip -S "$f" 2>/dev/null || true
  codesign -s - -f "$f" 2>/dev/null || true
done
mv "$D/bin/wine" "$D/bin/wine.real"
cat > "$D/bin/wine" <<'WRAP'
#!/bin/sh
# Wine's host libraries (gnutls, freetype) live beside the runner; dlopen finds them through the fallback path.
here=$(cd "$(dirname "$0")" && pwd)
export DYLD_FALLBACK_LIBRARY_PATH="$here/../lib${DYLD_FALLBACK_LIBRARY_PATH:+:$DYLD_FALLBACK_LIBRARY_PATH}:/usr/local/lib:/usr/lib"
exec "$here/wine.real" "$@"
WRAP
chmod +x "$D/bin/wine"
echo "$NAME" > "$D/version"
[ -n "${NO_DXMT:-}" ] || "$ROOT/scripts/add-dxmt.sh" "$D"
du -sh "$D"
