#!/bin/bash
# Fetch the pinned Wine (wine.pin) into $BUILD_ROOT/src/wine and run the generators Proton's build
# runs on it. Discards any change in that tree.
# Usage: scripts/prep-wine.sh   (logs to $BUILD_ROOT/build/prep-wine.log)
case "${1:-}" in -h|--help) sed -n "2,4p" "$0" | sed "s/^# \{0,1\}//"; exit 0;; esac
set -eu
. "$(dirname "$0")/env.sh"
W=$BUILD_ROOT/src/wine
LOG=$BUILD_ROOT/build/prep-wine.log
mkdir -p "$BUILD_ROOT/build" "$W"
export PATH=/opt/homebrew/opt/bison/bin:/opt/homebrew/opt/flex/bin:$PATH
repo=$(sed -n 's/^repo: //p' "$ROOT/wine.pin")
sha=$(sed -n 's/^sha: //p' "$ROOT/wine.pin")
cd "$W"
[ -d .git ] || git init -q .
git cat-file -e "$sha^{commit}" 2>/dev/null || git fetch -q --depth 1 "$repo" "$sha"
git checkout -qf --detach "$sha"
git clean -qxfd
{
  autoreconf -f && ./tools/make_requests
  # Generated sources Proton's Makefile.in makes (wine/vulkan.h, spec files).
  XDG_CACHE_HOME=$BUILD_ROOT/build/cache dlls/winevulkan/make_vulkan -x vk.xml -X video.xml
  tools/make_specfiles
} > "$LOG" 2>&1 || { tail -20 "$LOG"; exit 1; }
echo "Wine $sha ready in $W"
