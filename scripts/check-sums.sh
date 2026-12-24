#!/bin/bash
# Check a DXMT build folder against the SHA256SUMS inside it.
# Usage: scripts/check-sums.sh <dir>
set -euo pipefail
case "${1:-}" in -h|--help|"") sed -n 2,3p "$0" | sed 's/^# //'; exit 0;; esac
sed "s#  \./#  $1/#" "$1/SHA256SUMS" | shasum -a 256 -c --quiet - ||
  { echo "$1: files don't match SHA256SUMS" >&2; exit 1; }
