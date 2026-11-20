#!/bin/bash
# check.sh <producer command...>: host the context the producer prints ("context N") and report the
# host window's average colour in three captures of that window only.
D=$(cd "$(dirname "$0")" && pwd)
out=$D/prod.out; : > $out
"$@" > $out 2>&1 & ppid=$!
# CTX_NTH picks the Nth distinct context when a game makes several windows
for i in $(seq 1 300); do ctx=$(grep -o 'context [0-9]*' $out | awk '!s[$0]++' | sed -n "${CTX_NTH:-1}p" | cut -d' ' -f2); [ -n "$ctx" ] && break; sleep 0.2; done
[ -z "$ctx" ] && { echo "no context"; kill $ppid 2>/dev/null; exit 1; }
"$D/host" $ctx ${HOST_SECONDS:-8} > $D/host.out 2>&1 & hpid=$!
sleep ${HOST_WAIT:-2}; wid=$(grep -o 'window [0-9]*' $D/host.out | cut -d' ' -f2)
for i in 1 2 3; do screencapture -x -o -l$wid $D/cap$i.png; "$D/avg" $D/cap$i.png; sleep 0.7; done
rm -f $D/cap*.png
kill $hpid $ppid 2>/dev/null; wait 2>/dev/null
grep -E "flushed|rendered|wine-embed: (mode|presented)" $out | tail -3
