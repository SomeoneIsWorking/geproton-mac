#!/bin/bash
# Put the llvm-mingw pinned in arm64.pin (a Windows toolchain that knows ARM64EC) into a folder, once.
# Usage: scripts/get-llvm-mingw.sh <folder named like the pin>
set -euo pipefail
case "${1:-}" in -h|--help|"") sed -n 2,3p "$0" | sed 's/^# //'; exit 0;; esac
. "$(dirname "$0")/env.sh"
pin() { sed -n "s/^$1: //p" "$ROOT/arm64.pin"; }
M=$1
name=$(pin llvm-mingw)
[ "$(basename "$M")" = "$name" ] || { echo "the folder has to be called $name" >&2; exit 1; }
[ ! -d "$M" ] || exit 0
tag=$(echo "$name" | sed 's/llvm-mingw-\([0-9]*\)-.*/\1/')
curl -fsSL --retry 3 "https://github.com/mstorsjo/llvm-mingw/releases/download/$tag/$name.tar.xz" -o "$M.tar.xz"
echo "$(pin llvm-mingw-sha256)  $M.tar.xz" | shasum -a 256 -c -
tar -xJf "$M.tar.xz" -C "$(dirname "$M")"
rm "$M.tar.xz"
