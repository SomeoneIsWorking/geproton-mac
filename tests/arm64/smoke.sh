#!/bin/bash
# Make a prefix with a runner and run tests/cpu_cost.c in it as a 64-bit and a 32-bit x86 program, in a HOME of its own.
# Works for the arm64 Wine and for a packaged Rosetta runner, so their lines can be compared.
# Usage: tests/arm64/smoke.sh <runner-dir> <work-dir>   (work-dir is made and kept, prefix included)
set -euo pipefail
case "${1:-}" in -h|--help|"") sed -n 2,4p "$0" | sed 's/^# //'; exit 0;; esac
T=$(cd "$(dirname "$0")/.." && pwd)
WINE=$1/bin/wine
OUT=$2
mkdir -p "$OUT/home"
x86_64-w64-mingw32-gcc -O2 -o "$OUT/cpu_cost64.exe" "$T/cpu_cost.c"
i686-w64-mingw32-gcc -O2 -o "$OUT/cpu_cost32.exe" "$T/cpu_cost.c"
export HOME=$OUT/home WINEPREFIX=$OUT/prefix WINEDLLOVERRIDES="mscoree,mshtml=" WINEDEBUG=${WINEDEBUG:-fixme-all}
file "$1"/lib/wine/*-unix/wineserver "$1/bin/wineserver" 2>/dev/null | grep -o 'executable.*' | sed -n 1p || true
rc=0
"$WINE" wineboot -i || rc=$?
echo "wineboot exit $rc"
failed=0
for bits in 64 32; do
  rc=0
  "$WINE" "$OUT/cpu_cost$bits.exe" || rc=$?
  echo "cpu_cost$bits exit $rc"
  [ $rc = 0 ] || failed=1
done
"$1/bin/wineserver" -k || true
exit $failed
