#!/bin/bash
# Apply GE-Proton's Wine patch set (section 2 of patches/protonprep-valve-staging.sh)
# to src/proton-ge/wine, unchanged, then the macOS layer from patches/macos/.
# Usage: scripts/prep-wine.sh   (logs to build/prep-wine.log)
case "${1:-}" in -h|--help) sed -n "2,4p" "$0" | sed "s/^# \{0,1\}//"; exit 0;; esac
set -u
ROOT=$(cd "$(dirname "$0")/.." && pwd)
GE=$ROOT/src/proton-ge
mkdir -p "$ROOT/build"
LOG=$ROOT/build/prep-wine.log
export PATH=/opt/homebrew/opt/gpatch/libexec/gnubin:/opt/homebrew/opt/bison/bin:/opt/homebrew/opt/flex/bin:$PATH

# Section 2 verbatim, plus the patch helpers from the script header.
{
  sed -n '/^apply_patch()/,/^### (1) PREP SECTION/p' "$GE/patches/protonprep-valve-staging.sh" | sed '$d'
  sed -n '/^### (2) WINE PATCHING/,/^### END WINE PATCHING/p' "$GE/patches/protonprep-valve-staging.sh"
} > "$ROOT/build/ge-wine-section.sh"

cd "$GE" && bash "$ROOT/build/ge-wine-section.sh" > "$LOG" 2>&1
echo "GE section exit: $?"

# macOS layer (ours): patches/macos/*.patch in order.
cd "$GE/wine"
for p in "$ROOT"/patches/macos/*.patch; do
  [ -e "$p" ] || continue
  echo "MACOS: $(basename "$p")" >> "$LOG"
  patch -Np1 < "$p" >> "$LOG" 2>&1 || echo "MACOS PATCH FAILED: $p"
done
autoreconf -f >> "$LOG" 2>&1 && ./tools/make_requests >> "$LOG" 2>&1
# Generated sources Proton's Makefile.in makes (wine/vulkan.h, spec files).
XDG_CACHE_HOME=$ROOT/build/cache dlls/winevulkan/make_vulkan -x vk.xml -X video.xml >> "$LOG" 2>&1 || echo "make_vulkan FAILED"
tools/make_specfiles >> "$LOG" 2>&1 || echo "make_specfiles FAILED"
echo "failed hunks:"; grep -nE 'FAILED|rejects|malformed|Reversed' "$LOG" | head -40
