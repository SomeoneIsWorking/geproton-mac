#!/bin/bash
# Make an installed Wine whose host libraries are in its lib/ run from any folder: load commands name
# libraries from where they are, debug info is stripped, files are signed ad hoc again, and bin/wine becomes
# a wrapper that lets Wine find those libraries.
# Usage: scripts/make-relocatable.sh <runner-dir>
set -eu
case "${1:-}" in -h|--help|"") sed -n 2,5p "$0" | sed 's/^# //'; exit 0;; esac
. "$(dirname "$0")/env.sh"
D=$1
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
  case $f in */wine.app/*) continue ;; esac  # the arm64 loader keeps the signature with its entitlement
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
