#!/bin/bash
# Install the built Wine as a self-contained runner in dist/<name>: bin/wine (wrapper), bin/wine.real,
# bin/wineserver, lib/wine/..., and the x86_64 host libraries (gnutls, freetype, ...) in lib/.
# Debug info is stripped; stripped Mach-O files are re-signed ad hoc (as the linker signed them).
# DXMT (D3D9/10/11 on Metal, dxmt/BUILD) and dxwrapper (DirectDraw on that d3d9, dxwrapper/BUILD) are added with
# scripts/add-dxmt.sh and scripts/add-dxwrapper.sh; NO_DXMT=1 skips both.
# Usage: scripts/package-runner.sh [name]   (default GE-Proton11-12-macos-x86_64)
set -eu
case "${1:-}" in -h|--help) sed -n 2,7p "$0" | sed 's/^# \{0,1\}//'; exit 0;; esac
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
# Libraries name each other, and themselves, from where they are: no build path is left in a load command.
relocate() {
  local f=$1 dep rp rel
  case $f in "$D"/lib/wine/*) rel=../.. ;; "$D"/bin/*) rel=../lib ;; *) rel=. ;; esac
  case $f in *.dylib) install_name_tool -id "@loader_path/$(basename "$f")" "$f" ;; esac
  otool -L "$f" | awk 'NR>1 {print $1}' | grep -F "$BUILD_ROOT/" | while read -r dep; do
    install_name_tool -change "$dep" "@loader_path/$rel/$(basename "$dep")" "$f"
  done || true
  otool -l "$f" | awk '/LC_RPATH/ {r=1} r && $1=="path" {print $2; r=0}' | grep -E "^($BUILD_ROOT/|@loader_path/.*deps)" | while read -r rp; do
    install_name_tool -delete_rpath "$rp" "$f"
  done || true
}
find "$D/bin" "$D/lib" -type f \( -name '*.so' -o -name '*.dylib' -o -perm -u+x \) | while read -r f; do
  file -b "$f" | grep -q 'Mach-O' || continue
  strip -S "$f" 2>/dev/null || true
  relocate "$f"
  codesign -s - -f "$f" 2>/dev/null || true
done
mv "$D/bin/wine" "$D/bin/wine.real"
cat > "$D/bin/wine" <<'WRAP'
#!/bin/sh
# Wine's host libraries (gnutls, freetype) live beside the runner; dlopen finds them through the fallback path.
here=$(cd "$(dirname "$0")" && pwd)
export DYLD_FALLBACK_LIBRARY_PATH="$here/../lib${DYLD_FALLBACK_LIBRARY_PATH:+:$DYLD_FALLBACK_LIBRARY_PATH}:/usr/local/lib:/usr/lib"
# bin/wineboot, bin/winecfg and the other tool links point here; Wine runs a tool given as its first argument.
name=$(basename "$0"); [ "$name" = wine ] || set -- "$name" "$@"
exec "$here/wine.real" "$@"
WRAP
chmod +x "$D/bin/wine"
echo "$NAME" > "$D/version"
[ -n "${NO_DXMT:-}" ] || { "$ROOT/scripts/add-dxmt.sh" "$D"; "$ROOT/scripts/add-dxwrapper.sh" "$D"; }
"$ROOT/scripts/add-licenses.sh" "$D"
[ -n "${NO_FNA:-}" ] || "$ROOT/scripts/add-fna.sh" "$D"
du -sh "$D"
