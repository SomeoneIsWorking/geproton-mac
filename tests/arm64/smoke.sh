#!/bin/bash
# Make a prefix with a runner and run x86 programs in it, in a HOME of its own: tests/cpu_cost.c in 64 and 32 bits,
# tests/child_process.c starting each other, tests/shader_names.c, tests/sse_scalar.c, tests/odd_code.c,
# tests/syscall_write.c, tests/window_frame.c, tests/shared_data.c, tests/crash.c, tests/media_decode.c on tests/media/, and tests/fixed_base.c at 0x140000000 and 0x100000000.
# Works for the arm64 Wine and for a packaged Rosetta runner, so their lines can be compared.
# Usage: tests/arm64/smoke.sh <runner-dir> <work-dir>   (work-dir is made and kept, prefix included)
set -euo pipefail
case "${1:-}" in -h|--help|"") sed -n 2,6p "$0" | sed 's/^# //'; exit 0;; esac
T=$(cd "$(dirname "$0")/.." && pwd)
WINE=$1/bin/wine
OUT=$2
mkdir -p "$OUT/home"
for name in cpu_cost child_process shader_names sse_scalar odd_code syscall_write window_frame shared_data crash; do
  x86_64-w64-mingw32-gcc -O2 -o "$OUT/${name}64.exe" "$T/$name.c" -lgdi32
  i686-w64-mingw32-gcc -O2 -msse2 -mfpmath=sse -o "$OUT/${name}32.exe" "$T/$name.c" -lgdi32
done
MF="-lmfreadwrite -lmfplat -lmfuuid -lole32"
x86_64-w64-mingw32-gcc -O2 -o "$OUT/media_decode64.exe" "$T/media_decode.c" $MF
i686-w64-mingw32-gcc -O2 -msse2 -o "$OUT/media_decode32.exe" "$T/media_decode.c" $MF
for base in 0x140000000 0x100000000; do
  x86_64-w64-mingw32-gcc -O2 -o "$OUT/fixed_$base.exe" "$T/fixed_base.c" \
    -Wl,--disable-dynamicbase,--disable-reloc-section,--image-base=$base
done
export HOME=$OUT/home WINEPREFIX=$OUT/prefix WINEDLLOVERRIDES="mscoree,mshtml=" WINEDEBUG=${WINEDEBUG:-fixme-all}
file "$1"/lib/wine/*-unix/wineserver "$1/bin/wineserver" 2>/dev/null | grep -o 'executable.*' | sed -n 1p || true
rc=0
"$WINE" wineboot -i || rc=$?
echo "wineboot exit $rc"
failed=0
run() {
  rc=0
  "$WINE" "$@" || rc=$?
  echo "$(basename "$1") exit $rc"
  [ $rc = 0 ] || failed=1
}
run "$OUT/cpu_cost64.exe"
run "$OUT/cpu_cost32.exe"
run "$OUT/child_process64.exe" "$OUT/child_process32.exe"
run "$OUT/child_process32.exe" "$OUT/child_process64.exe"
# docs/issues/0014-new-thread-hangs-in-a-32-bit-child.md: only on a busy Mac, about once in 20
busy=()
for _ in $(seq "$(sysctl -n hw.ncpu)"); do yes > /dev/null & busy+=($!); done
hung=0
for _ in $(seq 60); do "$WINE" "$OUT/child_process64.exe" "$OUT/child_process32.exe" > "$OUT/busy.log" 2>&1 || { hung=$((hung + 1)); cat "$OUT/busy.log"; }; done
kill "${busy[@]}"
echo "child_process64.exe on a busy Mac: $hung of 60 failed"
[ $hung = 0 ] || failed=1
run "$OUT/shader_names64.exe"
run "$OUT/shader_names32.exe"
run "$OUT/sse_scalar64.exe"
run "$OUT/sse_scalar32.exe"
run "$OUT/shared_data64.exe"
run "$OUT/shared_data32.exe"
# docs/issues/0015-dust-crashes-while-loading.md
for bits in 64 32; do
  "$WINE" "$OUT/crash$bits.exe" > "$OUT/crash$bits.log" 2>&1 & crash=$!
  for _ in $(seq 60); do kill -0 $crash 2>/dev/null || break; sleep 1; done
  if kill -0 $crash 2>/dev/null; then echo "crash$bits.exe still there after 60 s"; kill $crash; failed=1; else echo "crash$bits.exe ended"; fi
done
# docs/issues/0011-code-that-rewrites-itself.md
KNOWN=two_views,debug_register,context_edited,x87_address
[ -d "$1/lib/wine/aarch64-unix" ] || KNOWN=$KNOWN,own_process_write,two_views_flushed,icebp,data_same_page,from_outside_paused,from_outside
run "$OUT/odd_code64.exe" -known $KNOWN
run "$OUT/odd_code32.exe" -known $KNOWN
# docs/issues/0016-old-code-after-a-system-call-wrote-beside-it.md
run "$OUT/syscall_write64.exe"
run "$OUT/syscall_write32.exe"
# docs/issues/0017-32-bit-boxes-cut-off.md
run "$OUT/window_frame64.exe"
run "$OUT/window_frame32.exe"
run "$OUT/fixed_0x140000000.exe"
run "$OUT/fixed_0x100000000.exe"
for media in pattern.wmv pattern.mp4; do
  run "$OUT/media_decode64.exe" "Z:${T//\//\\}\\media\\$media" 2
  run "$OUT/media_decode32.exe" "Z:${T//\//\\}\\media\\$media" 2
done
# what a prefix made by the Rosetta runner lacks (docs/issues/0012-dotnet-and-old-prefixes-on-arm64.md)
"$WINE" reg add 'HKLM\Software\Microsoft\Wow64\x86' /ve /d wow64cpu.dll /f
"$1/bin/wineserver" -k || true # a running session holds the DLL in memory
"$1/bin/wineserver" -w || true
rm -f "$WINEPREFIX/drive_c/windows/system32/xtajit64.dll"
run "$OUT/shared_data32.exe"
run "$OUT/shared_data64.exe"
"$1/bin/wineserver" -k || true
"$1/bin/wineserver" -w || true
[ ! -e "$WINEPREFIX/drive_c/windows/system32/xtajit64.dll" ] || { echo "xtajit64.dll came back"; failed=1; }
export WINEBOOTSTRAPMODE=1 # as while the prefix is updated
run "$OUT/shared_data64.exe"
"$1/bin/wineserver" -k || true
exit $failed
