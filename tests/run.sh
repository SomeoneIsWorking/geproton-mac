#!/bin/bash
# Run a test .exe under this repo's Wine in build/prefixes/smoke, filtering Wine's start-up noise.
# Usage: tests/run.sh <runner-dir> <exe> [args...]   e.g. tests/run.sh dist/wine-arm64 tests/build/seh_continue32.exe 20000 4
set -u
case "${1:-}" in -h|--help|"") sed -n 2,3p "$0" | sed 's/^# //'; exit 0;; esac
ROOT=$(cd "$(dirname "$0")/.." && pwd)
W=$1; shift
WINE=$W/bin/wine; WS=$W/bin/wineserver
[ -x "$WINE" ] || { echo "no wine in $W" >&2; exit 2; }
export WINEPREFIX=${WINEPREFIX:-$ROOT/build/prefixes/smoke}
export WINEDLLOVERRIDES="mscoree,mshtml="   # no Mono/Gecko install dialogs on a fresh prefix
export WINEDEBUG=${WINEDEBUG:-err+all,fixme-all}
"$WINE" "$@" 2>&1 | grep -vE 'try_map_free_area|machine-id|getaddrinfo|winebth|configuration directory|Failed to resolve'
rc=${PIPESTATUS[0]}
"$WS" -k 2>/dev/null
exit $rc
