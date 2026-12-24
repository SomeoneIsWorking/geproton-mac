#!/bin/bash
# Put DXMT (DirectDraw and D3D8/9/10/11 on Metal, dxmt/BUILD) into a packaged runner in place of wined3d's DLLs.
# The wined3d versions are kept in lib/wine/wined3d/<arch>/; undo with --remove.
# Usage: scripts/add-dxmt.sh <runner-dir> [dxmt-dir]   (dxmt-dir defaults to dist/dxmt-dl/<build>
# from dxmt/BUILD, or from dxmt/BUILD-arm64 for a native arm64 runner)
set -eu
case "${1:-}" in -h|--help|"") sed -n 2,5p "$0" | sed 's/^# //'; exit 0;; esac
. "$(dirname "$0")/env.sh"
R=$1; L=$R/lib/wine
if [ -d "$L/aarch64-windows" ]; then ARCHS=aarch64-windows U=aarch64-unix BUILD=$ROOT/dxmt/BUILD-arm64
elif [ -d "$L/x86_64-windows" ]; then ARCHS="x86_64-windows i386-windows" U=x86_64-unix BUILD=$ROOT/dxmt/BUILD
else echo "not a runner: $R" >&2; exit 1; fi
DLLS="d3d11 d3d10core dxgi d3d9 ddraw d3d8"
if [ "${2:-}" = --remove ]; then
  for a in $ARCHS; do for d in $DLLS; do
    if [ -f "$L/wined3d/$a/$d.dll" ]; then mv -f "$L/wined3d/$a/$d.dll" "$L/$a/$d.dll"
    elif [ -f "$R/DXMT" ]; then rm -f "$L/$a/$d.dll"; fi; done
    rm -f "$L/$a/winemetal.dll"; done
  rm -f "$L/$U/winemetal.so" "$R/DXMT"; rm -rf "$L/wined3d"; touch "$R/share/wine/wine.inf"; echo "DXMT removed from $R"; exit 0
fi
if [ -z "${2:-}" ]; then
  build=$(sed -n 's/^build: //p' "$BUILD")
  dl=$BUILD_ROOT/dist/dxmt-dl
  D=$dl/$build
  if [ ! -f "$D/SHA256SUMS" ]; then
    mkdir -p "$dl"
    curl -fsSL --retry 3 "https://github.com/SomeoneIsWorking/geproton-mac/releases/download/$build/$build.tar.gz" -o "$dl/$build.tar.gz"
    tar -xzf "$dl/$build.tar.gz" -C "$dl"
    rm "$dl/$build.tar.gz"
  fi
  echo "$(sed -n 's/^sums: //p' "$BUILD")  $D/SHA256SUMS" | shasum -a 256 -c --quiet - ||
    { echo "$D differs from the sums in $BUILD" >&2; exit 1; }
else
  D=$2
fi
[ -f "$D/$U/winemetal.so" ] || { echo "no DXMT build in $D" >&2; exit 1; }
"$ROOT/scripts/check-sums.sh" "$D"
# DirectDraw is only in a 32-bit build; D3D8 runs on DXMT's d3d9
need="d3d9 d3d8"; [ "$U" = aarch64-unix ] || need="$need ddraw"
for d in $need; do [ -f "$D/${ARCHS##* }/$d.dll" ] || { echo "$D has no $d.dll: build it with -Denable_d3d9=true" >&2; exit 1; }; done
for a in $ARCHS; do
  mkdir -p "$L/wined3d/$a"
  for d in $DLLS; do
    [ -f "$D/$a/$d.dll" ] || continue
    # a 64-bit-only Wine has no d3d8.dll to keep
    [ -f "$L/wined3d/$a/$d.dll" ] || [ ! -f "$L/$a/$d.dll" ] || cp -c "$L/$a/$d.dll" "$L/wined3d/$a/$d.dll"
    cp -f "$D/$a/$d.dll" "$L/$a/$d.dll"
  done
  cp -f "$D/$a/winemetal.dll" "$L/$a/winemetal.dll"
done
cp -f "$D/$U/winemetal.so" "$L/$U/winemetal.so"
cp -f "$D/SOURCE" "$R/DXMT"
# a newer wine.inf makes Wine update the system DLLs of prefixes made before this change
touch "$R/share/wine/wine.inf"
echo "DXMT $(cat "$D/SOURCE") added to $R"
