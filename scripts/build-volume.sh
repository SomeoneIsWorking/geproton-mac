#!/bin/bash
# A throwaway APFS volume at /Volumes/geproton to build a release on, kept as a sparse image in build/.
# Build there with BUILD_ROOT=/Volumes/geproton; `compact` returns space freed inside it, `remove` all of it.
# Usage: scripts/build-volume.sh create|compact|remove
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
  compact)
    # A sparse image doesn't shrink when files inside it go, and hdiutil can't compact APFS: copy it into a fresh one.
    OLD=$ROOT/build/volume-old.sparseimage
    [ ! -d "$V" ] || hdiutil detach -quiet "$V"
    mv "$IMG" "$OLD"
    hdiutil attach -quiet -nobrowse -mountpoint "$V-old" "$OLD"
    hdiutil create -quiet -size 30g -type SPARSE -fs APFS -volname geproton "${IMG%.sparseimage}"
    hdiutil attach -quiet -nobrowse "$IMG"
    ditto "$V-old" "$V"
    hdiutil detach -quiet "$V-old"
    rm -f "$OLD" ;;
  remove)
    [ ! -d "$V" ] || hdiutil detach -quiet "$V"
    rm -f "$IMG" ;;
  *) sed -n 2,4p "$0" | sed 's/^# //' ;;
esac
