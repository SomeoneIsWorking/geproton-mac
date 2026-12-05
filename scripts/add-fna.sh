#!/bin/bash
# Put FNA, for Windows XNA games, into a packaged runner's fna/ folder, building it first if
# $BUILD_ROOT/dist/fna is missing, and add its licences and sources to share/licenses/. Layout (a
# stable interface for fumarole; tell it and painted-wall before changing it):
#   fna/fna-launch.exe      runs an XNA game on FNA without changing its files:
#                           <wine> fna/fna-launch.exe <game exe> [args], in a prefix with .NET 4. It
#                           relinks the game's XNA assemblies to FNA in memory. Exit status: the
#                           game's, 2 for usage, 3 if launching fails. FNA_LAUNCH_LOG=<file> logs.
#   fna/*.dll, fna/SOURCE   FNA, FNA.NetStub, the i686 natives and fna-launch's own assemblies, used
#                           from here (nothing goes beside the game exe)
#   fna/tools/              convert-xna-videos.sh and theora-encode, WMV to .ogv (needs ffmpeg)
# Usage: scripts/add-fna.sh <runner-dir>
set -eu
case "${1:-}" in -h|--help|"") sed -n 2,11p "$0" | sed 's/^# \{0,1\}//'; exit 0;; esac
. "$(dirname "$0")/env.sh"
D=$1; F=$BUILD_ROOT/dist/fna; S=$BUILD_ROOT/src/fna-libs; X=$BUILD_ROOT/src/xiph
[ -f "$F/FNA.dll" ] && [ -f "$F/fna-launch.exe" ] || "$ROOT/scripts/build-fna.sh" > /dev/null
[ -x "$F/host/theora-encode" ] || "$ROOT/scripts/build-theora-encoder.sh" > /dev/null
rm -rf "$D/fna"; mkdir -p "$D/fna/tools"
cp "$F"/*.dll "$F"/fna-launch.exe* "$F/SOURCE" "$D/fna/"
cp "$F/host/theora-encode" "$ROOT/scripts/convert-xna-videos.sh" "$D/fna/tools/"
codesign -s - -f "$D/fna/tools/theora-encode" 2>/dev/null || true

L=$D/share/licenses; mkdir -p "$L"
cp "$S/fna/licenses/LICENSE" "$L/FNA-LICENSE.txt"
cp "$S/fna/licenses/lzxdecoder.LICENSE" "$L/FNA-lzxdecoder-LICENSE.txt"
cp "$S/fna/licenses/monoxna.LICENSE" "$L/FNA-monoxna-LICENSE.txt"
cp "$S/netstub/LICENSE" "$L/FNA.NetStub-LICENSE.txt"
cp "$S/fna/lib/FNA3D/LICENSE" "$L/FNA3D-LICENSE.txt"
cp "$S/fna/lib/FNA3D/MojoShader/LICENSE.txt" "$L/MojoShader-LICENSE.txt"
cp "$S/fna/lib/FAudio/LICENSE" "$L/FAudio-LICENSE.txt"
cp "$S/fna/lib/Theorafile/licenses/LICENSE" "$L/Theorafile-LICENSE.txt"
cp "$S/sdl3/LICENSE.txt" "$L/SDL-LICENSE.txt"
cp "$ROOT/fna/launch/Mono.Cecil-LICENSE.txt" "$L/Mono.Cecil-LICENSE.txt"
for p in ogg vorbis theora; do cp "$X/$p/COPYING" "$L/$p-COPYING.txt"; done
pin() { sed -n "s/^$1: //p" "$ROOT/fna.pin"; }
url() { local l; l=$(pin "$1"); echo "${l% *}" | sed 's/\.git$//'; }
ref() { local l; l=$(pin "$1"); echo "${l#* }"; }
sub() { git -C "$S/fna" submodule status --recursive | awk -v p="$1" '$2 == p {print $1}' | tr -d '+-'; }
cat >> "$L/SOURCES.md" <<SOURCES

## FNA, in fna/

| Part | Licence | Source |
|---|---|---|
| FNA | Ms-PL | $(url fna)/tree/$(ref fna) |
| FNA.NetStub | Ms-PL | $(url netstub)/tree/$(ref netstub) |
| FNA3D, with MojoShader | zlib | https://github.com/FNA-XNA/FNA3D/tree/$(sub lib/FNA3D) |
| FAudio | zlib | https://github.com/FNA-XNA/FAudio/tree/$(sub lib/FAudio) |
| Theorafile (with libogg, libvorbis, libtheora) | zlib, BSD-3-Clause | https://github.com/FNA-XNA/Theorafile/tree/$(sub lib/Theorafile) |
| SDL 3.4.22, the user's fork | zlib | $(url sdl3)/tree/$(ref sdl3) |
| fna-launch (geproton-mac) with Mono.Cecil 0.11.6 | MIT (Mono.Cecil) | https://github.com/jbevain/cecil/tree/0.11.6 |
| theora-encode: Xiph's encoder_example, libogg $(ref ogg), libvorbis $(ref vorbis), libtheora $(ref theora) | BSD-3-Clause | https://github.com/xiph |
SOURCES
du -sh "$D/fna"
