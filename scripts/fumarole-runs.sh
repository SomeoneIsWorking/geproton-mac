#!/bin/bash
# Launch a fumarole Windows game N times under this repo's Wine and report each run: reached (the
# game's own log printed the success pattern), failed (Wine log shows a known failure) or timeout.
# Every run is closed afterwards (wineserver -k for the game's prefix). WINE=<path> picks the Wine
# (default build/wine/wine; a packaged runner's bin/wine works too). Logs go to build/runs/<appid>-<n>.log.
# Usage: scripts/fumarole-runs.sh <appid> <runs> <game-log> <success-regex> [seconds]
#   e.g. scripts/fumarole-runs.sh 357300 5 "$HOME/Library/Application Support/fumarole/apps/Snakebird/Snakebird_Data/output_log.txt" 'Unloading [0-9]+ unused Assets' 90
set -u
case "${1:-}" in -h|--help|"") sed -n 2,6p "$0" | sed 's/^# \{0,1\}//'; exit 0;; esac
ROOT=$(cd "$(dirname "$0")/.." && pwd)
APP=$1 RUNS=$2 GAMELOG=$3 OK=$4 SECS=${5:-90}
FUMAROLE=${FUMAROLE:-$HOME/repo/fumarole/build/agent/src/fumarole}
WINE=${WINE:-$ROOT/build/wine/wine}
PREFIX="$HOME/Library/Application Support/fumarole/prefixes/$APP"
FAIL='Invalid handle|nested exception|stack overflow|Unhandled exception|wait timed out'
WINESERVER=$(dirname "$WINE")/wineserver; [ -x "$WINESERVER" ] || WINESERVER=$ROOT/build/wine/server/wineserver
# The build tree needs the host libraries on the fallback path; a packaged runner's bin/wine sets it itself.
[ "$WINE" = "$ROOT/build/wine/wine" ] && export DYLD_FALLBACK_LIBRARY_PATH=$ROOT/build/deps/lib
export WINEDEBUG=${WINEDEBUG:-err+all,fixme-all}
mkdir -p "$ROOT/build/runs"
reached=0
for n in $(seq 1 "$RUNS"); do
  L=$ROOT/build/runs/$APP-$n.log
  : > "$GAMELOG" 2>/dev/null || true
  "$FUMAROLE" launch "$APP" --wine "$WINE" > "$L" 2>&1 &
  FPID=$!
  result=timeout; start=$(date +%s)
  while [ $(( $(date +%s) - start )) -lt "$SECS" ]; do
    if grep -qE "$OK" "$GAMELOG" 2>/dev/null; then result=reached; break; fi
    if grep -qE "$FAIL" "$L"; then result="failed: $(grep -m1 -oE "$FAIL" "$L")"; break; fi
    kill -0 $FPID 2>/dev/null || { result="exited early"; break; }
    sleep 1
  done
  echo "run $n: $result after $(( $(date +%s) - start ))s"
  [ "$result" = reached ] && reached=$((reached+1))
  # close this run: wineserver -k ends exactly the processes of this prefix's Wine session
  WINEPREFIX="$PREFIX" "$WINESERVER" -k 2>/dev/null
  wait $FPID 2>/dev/null
done
echo "reached $reached of $RUNS"
