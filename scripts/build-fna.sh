#!/bin/bash
# Build FNA (fna.pin) for 32-bit Windows XNA games: FNA.dll (net4.0) and its native libraries as
# i686 Windows DLLs (SDL3, FNA3D with its Direct3D 11 driver, FAudio, Theorafile) with MinGW-w64,
# FNA.NetStub, and fna-launch (fna/launch), into $BUILD_ROOT/dist/fna/. Needs Homebrew's mingw-w64 and cmake, the .NET SDK and Mono.
# Usage: scripts/build-fna.sh
set -eu
case "${1:-}" in -h|--help) sed -n 2,5p "$0" | sed 's/^# \{0,1\}//'; exit 0;; esac
. "$(dirname "$0")/env.sh"
S=$BUILD_ROOT/src/fna-libs; B=$BUILD_ROOT/build/fna; OUT=$BUILD_ROOT/dist/fna
mkdir -p "$S" "$B" "$OUT"
LOG=$B/build.log; : > "$LOG"
fetch() { # name -> checkout of its pinned commit in $S/<name>
  local line repo sha d=$S/$1
  line=$(sed -n "s/^$1: //p" "$ROOT/fna.pin"); repo=${line% *}; sha=${line#* }
  [ -d "$d/.git" ] || git init -q "$d"
  git -C "$d" cat-file -e "$sha^{commit}" 2>/dev/null || git -C "$d" fetch -q --depth 1 "$repo" "$sha"
  git -C "$d" checkout -qf --detach "$sha"
}
fetch fna; fetch sdl3; fetch netstub
git -C "$S/fna" submodule -q update --init --depth 1 --recommend-shallow
git -C "$S/fna/lib/FNA3D" submodule -q update --init --depth 1 MojoShader
L=$S/fna/lib

TC=$S/sdl3/build-scripts/cmake-toolchain-mingw64-i686.cmake
# SSE float math, not GCC's i686 default of x87: Rosetta runs x87 code many times slower, and
# FAudio mixed slower than real time (crackling). Stack realignment because callers from 32-bit
# Windows and Mono code keep only 4-byte stack alignment.
CPU="-msse2 -mfpmath=sse -mstackrealign"
FLAGS="-O2 $CPU $PREFIX_MAP"
# No libgcc or libwinpthread DLLs to carry: link them in.
LINK="-static-libgcc -Wl,-Bstatic -lwinpthread -Wl,-Bdynamic"
cm() { # source build-dir [cmake args]
  local src=$1 dir=$2; shift 2
  cmake -S "$src" -B "$dir" -G Ninja -DCMAKE_TOOLCHAIN_FILE="$TC" -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_C_FLAGS="$FLAGS" -DCMAKE_CXX_FLAGS="$FLAGS" -DCMAKE_SHARED_LINKER_FLAGS="$LINK" \
    -DCMAKE_INSTALL_PREFIX="$B/prefix" "$@" >> "$LOG" 2>&1
  cmake --build "$dir" >> "$LOG" 2>&1
}
{ cm "$S/sdl3" "$B/sdl3" -DSDL_SHARED=ON -DSDL_STATIC=OFF -DSDL_TEST_LIBRARY=OFF -DSDL_TESTS=OFF \
    && cmake --install "$B/sdl3" >> "$LOG" 2>&1
  cm "$L/FNA3D" "$B/fna3d" -DBUILD_SDL3=ON -DCMAKE_PREFIX_PATH="$B/prefix"
  cm "$L/FAudio" "$B/faudio" -DBUILD_SDL3=ON -DCMAKE_PREFIX_PATH="$B/prefix"
} || { tail -30 "$LOG"; exit 1; }
# Theorafile has only a Makefile, which knows a MinGW target by its triplet.
( cd "$L/Theorafile" && git clean -qxf && make CC="i686-w64-mingw32-gcc $CPU $PREFIX_MAP" \
    && mv libtheorafile.dll "$B/" && git clean -qxf ) >> "$LOG" 2>&1 || { tail -30 "$LOG"; exit 1; }
# Mono loads a P/Invoke library from beside the game exe, not from an x86/ folder, so these sit
# with FNA.dll, and all of dist/fna goes beside the game exe.
cp "$B/sdl3/SDL3.dll" "$B/fna3d/FNA3D.dll" "$B/faudio/FAudio.dll" "$B/libtheorafile.dll" "$OUT/"
NATIVES="SDL3.dll FNA3D.dll FAudio.dll libtheorafile.dll"
( cd "$OUT" && i686-w64-mingw32-strip --strip-debug $NATIVES )

# FNA.dll for .NET Framework 4.0, the runtime XNA 4 games use.
dotnet build "$S/fna/FNA.NetFramework.csproj" -c Release -o "$B/fna-out" -p:PathMap="$BUILD_ROOT=/geproton-mac" \
  -p:Deterministic=true >> "$LOG" 2>&1 || { tail -30 "$LOG"; exit 1; }
cp "$B/fna-out/FNA.dll" "$OUT/"
# FNA.NetStub: XNA's Xbox Live types (GamerServices, Net), an old-style project that builds FNA.csproj
# beside it as ../FNA (this checkout, the file system being case-insensitive). Mono's msbuild builds it.
msbuild "$S/netstub/FNA.NetStub.csproj" -nologo -v:m -p:Configuration=Release -p:Platform=x86 \
  -p:PathMap="$BUILD_ROOT=/geproton-mac" -p:Deterministic=true >> "$LOG" 2>&1 || { tail -30 "$LOG"; exit 1; }
cp "$S/netstub/bin/Release/FNA.NetStub.dll" "$OUT/"
# fna-launch: runs an XNA game on FNA from its unmodified files (fna/launch/fna-launch.cpp).
rm -rf "$OUT/relink"
dotnet build "$ROOT/fna/launch/FnaLaunch.csproj" -c Release -o "$B/launch" -p:PathMap="$ROOT=/geproton-mac" \
  -p:DebugType=none -p:EnableSourceLink=false >> "$LOG" 2>&1 || { tail -30 "$LOG"; exit 1; }
cp "$B/launch/FnaLaunch.dll" "$B/launch/Mono.Cecil.dll" "$ROOT/fna/launch/fna-launch.exe.config" "$OUT/"
i686-w64-mingw32-g++ -O2 $CPU $PREFIX_MAP -municode -static -s -o "$OUT/fna-launch.exe" \
  "$ROOT/fna/launch/fna-launch.cpp" -lshlwapi -lole32 -luuid >> "$LOG" 2>&1 || { tail -30 "$LOG"; exit 1; }
{ echo "FNA $(git -C "$S/fna" rev-parse HEAD)"; echo "SDL $(git -C "$S/sdl3" rev-parse HEAD)"
  echo "FNA.NetStub $(git -C "$S/netstub" rev-parse HEAD)"
  git -C "$S/fna" submodule status --recursive | awk '{print $2, $1}'; } > "$OUT/SOURCE"
( cd "$OUT" && i686-w64-mingw32-objdump -p $NATIVES ) | awk '/DLL Name/ {print $3}' | sort -u | tr '\n' ' '; echo
ls -l "$OUT"
