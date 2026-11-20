#!/bin/bash
# Build the arm64 Windows test programs here against build/wine-arm64 (Wine's own headers and
# import libraries, with the same TEB and shared-data settings as scripts/build-wine-arm64.sh).
# Output: tests/arm64/build/*.exe
set -eu
case "${1:-}" in -h|--help) sed -n 2,4p "$0" | sed 's/^# \{0,1\}//'; exit 0;; esac
T=$(cd "$(dirname "$0")" && pwd); ROOT=$(cd "$T/../.." && pwd)
B=$ROOT/build/wine-arm64; S=$ROOT/src/proton-ge/wine; LLVM=/opt/homebrew/opt/llvm/bin
DEFS=$(sed -n 's/^SHARED="\(.*\)"$/\1/p' "$ROOT/scripts/build-wine-arm64.sh")
export PATH=$LLVM:/opt/homebrew/opt/lld/bin:$PATH
mkdir -p "$T/build"
for c in "$T"/teb_switch.c; do
  n=$(basename "$c" .c)
  $LLVM/clang -c -o "$T/build/$n.o" "$c" -I"$B/include" -I"$S/include" -I"$S/include/msvcrt" -D_UCRT \
    -D__WINE_PE_BUILD $DEFS -target aarch64-windows --no-default-config -O2
  (cd "$B" && tools/winegcc/winegcc -o "$T/build/$n.exe" --wine-objdir . -b aarch64-windows -mconsole "$T/build/$n.o" \
    dlls/winecrt0/aarch64-windows/libwinecrt0.a libs/compiler-rt/aarch64-windows/libcompiler-rt.a \
    dlls/ucrtbase/aarch64-windows/libucrtbase.a dlls/kernel32/aarch64-windows/libkernel32.a \
    dlls/ntdll/aarch64-windows/libntdll.a)
done
ls "$T/build"/*.exe
