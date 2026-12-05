#!/bin/bash
# A throwaway APFS volume at /Volumes/geproton to build a release on, kept as a sparse image in build/.
# Build there with BUILD_ROOT=/Volumes/geproton; `remove` gives the disk space back.
# Usage: scripts/build-volume.sh create|remove
set -eu
ROOT=$(cd "$(dirname "$0")/.." && pwd)
IMG=$ROOT/build/volume.sparseimage
V=/Volumes/geproton
case "${1:-}" in
  create)
    mkdir -p "$ROOT/build"
    [ -f "$IMG" ] || hdiutil create -quiet -size 30g -type SPARSE -fs APFS -volname geproton "${IMG%.sparseimage}"
    [ -d "$V" ] || hdiutil attach -quiet -nobrowse "$IMG"
    echo "BUILD_ROOT=$V" ;;
  remove)
    [ ! -d "$V" ] || hdiutil detach -quiet "$V"
    rm -f "$IMG" ;;
  *) sed -n 2,4p "$0" | sed 's/^# //' ;;
esac
