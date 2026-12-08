#!/bin/bash
# Put DXMT (D3D9/10/11 on Metal, and DirectDraw when built) into a packaged runner in place of wined3d's DLLs.
# The wined3d versions are kept in lib/wine/wined3d/<arch>/; undo with --remove.
# Usage: scripts/add-dxmt.sh <runner-dir> [dxmt-dir]   (dxmt-dir defaults to dist/dxmt-dl/dxmt-<sha> from dxmt/BUILD)
set -eu
case "${1:-}" in -h|--help|"") sed -n 2,4p "$0" | sed 's/^# //'; exit 0;; esac
. "$(dirname "$0")/env.sh"
R=$1; L=$R/lib/wine
[ -d "$L/x86_64-windows" ] || { echo "not a runner: $R" >&2; exit 1; }
DLLS="d3d11 d3d10core dxgi d3d9 ddraw"
if [ "${2:-}" = --remove ]; then
  # dxwrapper's ddraw runs on DXMT's d3d9, so it goes first
  "$ROOT/scripts/add-dxwrapper.sh" "$R" --remove
  for a in x86_64-windows i386-windows; do for d in $DLLS; do
    [ -f "$L/wined3d/$a/$d.dll" ] && mv -f "$L/wined3d/$a/$d.dll" "$L/$a/$d.dll"; done
    rm -f "$L/$a/winemetal.dll"; done
  rm -f "$L/x86_64-unix/winemetal.so" "$R/DXMT"; rm -rf "$L/wined3d"; touch "$R/share/wine/wine.inf"; echo "DXMT removed from $R"; exit 0
fi
rel=$(sed -n 's/^release: //p' "$ROOT/dxmt/BUILD")
D=${2:-$BUILD_ROOT/dist/dxmt-dl/${rel}}
if [ -z "${2:-}" ] && [ ! -f "$D/x86_64-unix/winemetal.so" ]; then
  # fetch the recorded release and check the tarball against dxmt/BUILD
  want=$(sed -n "s/^sha256 $rel.tar.gz: //p" "$ROOT/dxmt/BUILD")
  mkdir -p "$BUILD_ROOT/dist/dxmt-dl"
  gh release download "$rel" -R SomeoneIsWorking/geproton-mac -D "$BUILD_ROOT/dist/dxmt-dl" --clobber
  got=$(shasum -a 256 "$BUILD_ROOT/dist/dxmt-dl/$rel.tar.gz" | cut -d' ' -f1)
  [ "$got" = "$want" ] || { echo "$rel.tar.gz sha256 $got, dxmt/BUILD says $want" >&2; exit 1; }
  tar -xzf "$BUILD_ROOT/dist/dxmt-dl/$rel.tar.gz" -C "$BUILD_ROOT/dist/dxmt-dl" && rm "$BUILD_ROOT/dist/dxmt-dl/$rel.tar.gz"
fi
[ -f "$D/x86_64-unix/winemetal.so" ] || { echo "no DXMT build in $D" >&2; exit 1; }
(cd "$D" && shasum -a 256 -c --quiet SHA256SUMS) || { echo "DXMT sums don't match" >&2; exit 1; }
# builds made without d3d9=true have no d3d9.dll; builds with DXMT's own ddraw replace dxwrapper's
DLLS="d3d11 d3d10core dxgi d3d9"
[ -f "$D/x86_64-windows/d3d9.dll" ] || DLLS="d3d11 d3d10core dxgi"
if [ -f "$D/i386-windows/ddraw.dll" ]; then
  "$ROOT/scripts/add-dxwrapper.sh" "$R" --remove
  DLLS="$DLLS ddraw"
fi
for a in x86_64-windows i386-windows; do
  mkdir -p "$L/wined3d/$a"
  for d in $DLLS; do
    [ -f "$L/wined3d/$a/$d.dll" ] || cp -c "$L/$a/$d.dll" "$L/wined3d/$a/$d.dll"
    cp -f "$D/$a/$d.dll" "$L/$a/$d.dll"
  done
  cp -f "$D/$a/winemetal.dll" "$L/$a/winemetal.dll"
done
cp -f "$D/x86_64-unix/winemetal.so" "$L/x86_64-unix/winemetal.so"
cp -f "$D/SOURCE" "$R/DXMT"
# a newer wine.inf makes Wine update the system DLLs of prefixes made before this change
touch "$R/share/wine/wine.inf"
echo "DXMT $(cat "$D/SOURCE") added to $R"
