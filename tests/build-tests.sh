#!/bin/bash
# Build the Windows test programs in tests/ as x86 and x64 .exe with clang-cl + lld-link against xwin.
# Needs ~/.local/share/xwin-x86 and ~/.local/share/xwin (xwin splat). Output: tests/build/*.exe
set -eu
case "${1:-}" in -h|--help) sed -n 2,3p "$0" | sed 's/^# //'; exit 0;; esac
T=$(cd "$(dirname "$0")" && pwd); mkdir -p "$T/build"
LLVM=/opt/homebrew/opt/llvm/bin
for c in "$T"/*.c; do
  n=$(basename "$c" .c)
  for a in x86 x86_64; do
    X=$HOME/.local/share/xwin; [ $a = x86 ] && X=$HOME/.local/share/xwin-x86
    tgt=i686-pc-windows-msvc; [ $a = x86_64 ] && tgt=x86_64-pc-windows-msvc
    sfx=32; [ $a = x86_64 ] && sfx=64
    $LLVM/clang-cl --target=$tgt -O2 /MT -fuse-ld=lld -imsvc "$X/crt/include" -imsvc "$X/sdk/include/ucrt" -imsvc "$X/sdk/include/um" -imsvc "$X/sdk/include/shared" \
      -Fe"$T/build/${n}${sfx}.exe" -Fo"$T/build/${n}${sfx}.obj" /Tc"$c" /link user32.lib gdi32.lib d3d9.lib d3d11.lib dxgi.lib dxguid.lib dinput8.lib ole32.lib /libpath:"$X/crt/lib/$a" /libpath:"$X/sdk/lib/um/$a" /libpath:"$X/sdk/lib/ucrt/$a"
  done
done
ls "$T/build"/*.exe
