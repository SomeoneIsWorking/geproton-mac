#!/bin/bash
# Pack a packaged runner as the release asset, <out-dir>/<name>.tar.gz with <name>.sha512sum, after
# checking that no file in it names a home folder or this user. The one path under /Users/ allowed is
# GitHub's build machine, which DXMT's CI build records in winemetal.so.
# Usage: scripts/archive-runner.sh [runner-dir] [out-dir]
set -eu
case "${1:-}" in -h|--help) sed -n 2,5p "$0" | sed 's/^# //'; exit 0;; esac
. "$(dirname "$0")/env.sh"
R=${1:-$BUILD_ROOT/dist/GE-Proton11-12-macos-x86_64}
OUT=${2:-$BUILD_ROOT/dist/release}
name=$(basename "$R")
[ -x "$R/bin/wine" ] || { echo "not a runner: $R" >&2; exit 1; }
mkdir -p "$OUT"
COPYFILE_DISABLE=1 tar --no-xattrs --no-mac-metadata --uid 0 --gid 0 --uname root --gname root \
  -czf "$OUT/$name.tar.gz" -C "$(dirname "$R")" "$name"
# The check reads the tarball itself, unpacked.
check=$(mktemp -d "$OUT/check.XXXXXX"); trap 'rm -rf "$check"' EXIT
tar -xzf "$OUT/$name.tar.gz" -C "$check"
"$ROOT/scripts/check-paths.py" "$check/$name" "$(id -un)"
(cd "$OUT" && shasum -a 512 "$name.tar.gz" > "$name.sha512sum" && shasum -a 256 "$name.tar.gz")
