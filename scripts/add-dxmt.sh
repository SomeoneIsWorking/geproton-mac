#!/bin/bash
# Put DXMT (DirectDraw and D3D8/9/10/11 on Metal, dxmt/BUILD) into a packaged runner in place of wined3d's DLLs.
# The wined3d versions are kept in lib/wine/wined3d/<arch>/; undo with --remove.
# Usage: scripts/add-dxmt.sh <runner-dir> [dxmt-dir]   (dxmt-dir defaults to dist/dxmt-dl/<build> from dxmt/BUILD)
set -eu
case "${1:-}" in -h|--help|"") sed -n 2,4p "$0" | sed 's/^# //'; exit 0;; esac
. "$(dirname "$0")/env.sh"
R=$1; L=$R/lib/wine
[ -d "$L/x86_64-windows" ] || { echo "not a runner: $R" >&2; exit 1; }
DLLS="d3d11 d3d10core dxgi d3d9 ddraw d3d8"
if [ "${2:-}" = --remove ]; then
  for a in x86_64-windows i386-windows; do for d in $DLLS; do
    [ -f "$L/wined3d/$a/$d.dll" ] && mv -f "$L/wined3d/$a/$d.dll" "$L/$a/$d.dll"; done
    rm -f "$L/$a/winemetal.dll"; done
  rm -f "$L/x86_64-unix/winemetal.so" "$R/DXMT"; rm -rf "$L/wined3d"; touch "$R/share/wine/wine.inf"; echo "DXMT removed from $R"; exit 0
fi
if [ -z "${2:-}" ]; then
  build=$(sed -n 's/^build: //p' "$ROOT/dxmt/BUILD")
  dl=$BUILD_ROOT/dist/dxmt-dl
  D=$dl/$build
  if [ ! -f "$D/SHA256SUMS" ]; then
    mkdir -p "$dl"
    curl -fsSL --retry 3 "https://github.com/SomeoneIsWorking/geproton-mac/releases/download/$build/$build.tar.gz" -o "$dl/$build.tar.gz"
    tar -xzf "$dl/$build.tar.gz" -C "$dl"
    rm "$dl/$build.tar.gz"
  fi
  echo "$(sed -n 's/^sums: //p' "$ROOT/dxmt/BUILD")  $D/SHA256SUMS" | shasum -a 256 -c --quiet - ||
    { echo "$D differs from dxmt/BUILD's sums" >&2; exit 1; }
else
  D=$2
fi
[ -f "$D/x86_64-unix/winemetal.so" ] || { echo "no DXMT build in $D" >&2; exit 1; }
"$ROOT/scripts/check-sums.sh" "$D"
# DirectDraw is 32-bit only; D3D8 runs on DXMT's d3d9
for d in d3d9 ddraw d3d8; do [ -f "$D/i386-windows/$d.dll" ] || { echo "$D has no $d.dll: build it with -Denable_d3d9=true" >&2; exit 1; }; done
for a in x86_64-windows i386-windows; do
  mkdir -p "$L/wined3d/$a"
  for d in $DLLS; do
    [ -f "$D/$a/$d.dll" ] || continue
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
