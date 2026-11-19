#!/bin/bash
# Install the packaged runner (dist/<name>) into openSU's runners folder,
# ~/Library/Application Support/openSU/wine/runners/<name>, as an APFS clone (no extra disk space).
# Usage: scripts/install-runner.sh [dist-runner-dir] [runners-dir]   Replaces an existing install of the same name.
set -eu
case "${1:-}" in -h|--help) sed -n 2,4p "$0" | sed 's/^# //'; exit 0;; esac
ROOT=$(cd "$(dirname "$0")/.." && pwd)
SRC=${1:-$ROOT/dist/GE-Proton11-12-macos-x86_64}
DEST_DIR=${2:-$HOME/Library/Application Support/openSU/wine/runners}
[ -x "$SRC/bin/wine" ] || { echo "not a runner: $SRC" >&2; exit 1; }
name=$(basename "$SRC"); dest=$DEST_DIR/$name
mkdir -p "$DEST_DIR"
rm -rf "$dest.new"
cp -cR "$SRC" "$dest.new"
rm -rf "$dest"; mv "$dest.new" "$dest"
"$dest/bin/wine" --version
echo "installed: $dest"
