#!/bin/bash
# Run a test .exe under this repo's Wine in build/prefixes/smoke, filtering Wine's start-up noise.
# Usage: tests/run.sh <wine-build-dir> <exe> [args...]   e.g. tests/run.sh build/wine tests/build/seh_continue32.exe 20000 4
set -u
case "${1:-}" in -h|--help|"") sed -n 2,3p "$0" | sed 's/^# //'; exit 0;; esac
ROOT=$(cd "$(dirname "$0")/.." && pwd)
W=$1; shift
export WINEPREFIX=$ROOT/build/prefixes/smoke DYLD_FALLBACK_LIBRARY_PATH=$ROOT/build/deps/lib
export WINEDLLOVERRIDES="mscoree,mshtml="   # no Mono/Gecko install dialogs on a fresh prefix
export WINEDEBUG=${WINEDEBUG:-err+all,fixme-all}
"$W/wine" "$@" 2>&1 | grep -vE 'try_map_free_area|machine-id|getaddrinfo|winebth|configuration directory|Failed to resolve'
rc=${PIPESTATUS[0]}
"$W/server/wineserver" -k 2>/dev/null
exit $rc
