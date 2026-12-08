#!/bin/bash
# Put dxwrapper (DirectDraw/Direct3D 1-7 on d3d9, the build named in dxwrapper/BUILD) into a packaged runner as its
# 32-bit ddraw.dll, marked as a Wine builtin. Wine's ddraw is kept in lib/wine/wined3d/i386-windows/; undo with --remove.
# Usage: scripts/add-dxwrapper.sh <runner-dir> [--remove]
set -eu
case "${1:-}" in -h|--help|"") sed -n 2,4p "$0" | sed 's/^# //'; exit 0;; esac
. "$(dirname "$0")/env.sh"
R=$1; L=$R/lib/wine
[ -d "$L/i386-windows" ] || { echo "not a runner: $R" >&2; exit 1; }
if [ "${2:-}" = --remove ]; then
  [ -f "$L/wined3d/i386-windows/ddraw.dll" ] && mv -f "$L/wined3d/i386-windows/ddraw.dll" "$L/i386-windows/ddraw.dll"
  rm -f "$R/DXWRAPPER"; touch "$R/share/wine/wine.inf"; echo "dxwrapper removed from $R"; exit 0
fi
rel=$(sed -n 's/^release: //p' "$ROOT/dxwrapper/BUILD")
D=$BUILD_ROOT/dist/dxwrapper-dl/$rel
if [ ! -f "$D/dxwrapper.dll" ]; then
  # fetch the recorded release and check the tarball against dxwrapper/BUILD
  want=$(sed -n "s/^sha256 $rel.tar.gz: //p" "$ROOT/dxwrapper/BUILD")
  mkdir -p "$BUILD_ROOT/dist/dxwrapper-dl"
  gh release download "$rel" -R SomeoneIsWorking/geproton-mac -D "$BUILD_ROOT/dist/dxwrapper-dl" --clobber
  got=$(shasum -a 256 "$BUILD_ROOT/dist/dxwrapper-dl/$rel.tar.gz" | cut -d' ' -f1)
  [ "$got" = "$want" ] || { echo "$rel.tar.gz sha256 $got, dxwrapper/BUILD says $want" >&2; exit 1; }
  tar -xzf "$BUILD_ROOT/dist/dxwrapper-dl/$rel.tar.gz" -C "$BUILD_ROOT/dist/dxwrapper-dl"
  rm -f "${BUILD_ROOT:?}/dist/dxwrapper-dl/${rel:?}.tar.gz"
fi
(cd "$D" && shasum -a 256 -c --quiet SHA256SUMS) || { echo "dxwrapper sums don't match" >&2; exit 1; }
WINEBUILD=$BUILD_ROOT/build/wine/tools/winebuild/winebuild
[ -x "$WINEBUILD" ] || { echo "no winebuild at $WINEBUILD: build Wine first (scripts/build-wine.sh)" >&2; exit 1; }
mkdir -p "$L/wined3d/i386-windows"
[ -f "$L/wined3d/i386-windows/ddraw.dll" ] || cp -c "$L/i386-windows/ddraw.dll" "$L/wined3d/i386-windows/ddraw.dll"
cp -f "$D/dxwrapper.dll" "$L/i386-windows/ddraw.dll"
"$WINEBUILD" --builtin "$L/i386-windows/ddraw.dll"
cp -f "$D/SOURCE" "$R/DXWRAPPER"
# a newer wine.inf makes Wine update the system DLLs of prefixes made before this change
touch "$R/share/wine/wine.inf"
echo "dxwrapper $(cat "$D/SOURCE") added to $R as ddraw.dll"
