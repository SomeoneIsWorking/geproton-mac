#!/bin/bash
# Put the licences and source pointers of everything in a packaged runner into its share/licenses/.
# Usage: scripts/add-licenses.sh <runner-dir>
set -eu
case "${1:-}" in -h|--help|"") sed -n 2,3p "$0" | sed 's/^# //'; exit 0;; esac
. "$(dirname "$0")/env.sh"
L=$1/share/licenses; mkdir -p "$L"
if [ -d "$1/lib/wine/aarch64-windows" ]; then
  W=$BUILD_ROOT/src/wine-arm64; P=$BUILD_ROOT/build/deps-arm64; DXMT=$ROOT/dxmt/BUILD-arm64
  wine_sha=$(sed -n 's/^wine: //p' "$ROOT/arm64.pin"); wine_is="WineHQ's 12.0-rc3, plus the macOS layer"
  fex_sha=$(sed -n 's/^fex: //p' "$ROOT/arm64.pin"); cp "$BUILD_ROOT/src/fex/LICENSE" "$L/FEX-LICENSE.txt"
  gh api "repos/llvm/llvm-project/contents/libcxx/LICENSE.TXT" -H 'Accept: application/vnd.github.raw' > "$L/libcxx-LICENSE.txt"
  gl_repo=$(sed -n 's/^opengl-repo: //p' "$ROOT/arm64.pin"); gl_sha=$(sed -n 's/^opengl: //p' "$ROOT/arm64.pin")
  EXTRA="
| FEX (xtajit64.dll and its parts) | MIT | https://github.com/SomeoneIsWorking/FEX/tree/$fex_sha |
| LLVM's C++ runtime (linked into FEX and DXMT) | Apache-2.0 with LLVM exception | https://github.com/mstorsjo/llvm-mingw |
| WineMetalGL (lib/winemetalgl), with parts of Wine (LGPL-2.1-or-later), SPIRV-Cross (Apache-2.0), glslang (BSD-3-Clause and others) and Microsoft's reference tessellator (MIT) | LGPL-3.0-or-later | https://github.com/$gl_repo/tree/$gl_sha |"
else
  W=$BUILD_ROOT/src/wine; P=$BUILD_ROOT/build/deps; DXMT=$ROOT/dxmt/BUILD EXTRA=
  wine_sha=$(sed -n 's/^sha: //p' "$ROOT/wine.pin"); wine_is="GE-Proton11-12's, plus the macOS layer"
fi
S=$P-src
read -r dxmt_repo dxmt_sha <<<"$(sed -n 's/^source: //p' "$DXMT")"
cp "$W/LICENSE" "$L/Wine-LICENSE.txt"; cp "$W/COPYING.LIB" "$L/Wine-LGPL-2.1.txt"
gh api "repos/$dxmt_repo/contents/LICENSE?ref=$dxmt_sha" -H 'Accept: application/vnd.github.raw' > "$L/DXMT-LICENSE.txt"
gh api "repos/llvm/llvm-project/contents/llvm/LICENSE.TXT?ref=llvmorg-15.0.7" -H 'Accept: application/vnd.github.raw' > "$L/LLVM-LICENSE.txt"
for f in COPYING COPYING.LESSERv3 COPYINGv2; do cp "$S/gmp-6.3.0/$f" "$L/gmp-$f.txt"; done
for f in COPYING.LESSERv3 COPYINGv2; do cp "$S/nettle-3.10.1/$f" "$L/nettle-$f.txt"; done
cp "$S/gnutls-3.8.9/COPYING.LESSERv2" "$L/gnutls-LGPL-2.1.txt"
cp "$S/freetype-2.13.3/docs/FTL.TXT" "$L/freetype-FTL.txt"
cp "$P/MoltenVK-LICENSE" "$L/MoltenVK.txt"
cp "$S/ffmpeg-8.0.1/COPYING.LGPLv2.1" "$L/FFmpeg-LGPL-2.1.txt"
cat > "$L/SOURCES.md" <<SOURCES
# Sources of this runner

| Part | Licence | Source |
|---|---|---|
| Wine ($wine_is) | LGPL-2.1-or-later | https://github.com/SomeoneIsWorking/wine/tree/$wine_sha |
| DXMT (d3d11, d3d10core, dxgi, d3d9, d3d8, ddraw, winemetal) | LGPL-2.1-or-later | https://github.com/$dxmt_repo/tree/$dxmt_sha |
| LLVM 15.0.7 (linked into winemetal.so) | Apache-2.0 with LLVM exception | https://github.com/llvm/llvm-project/tree/llvmorg-15.0.7 |
| GnuTLS 3.8.9 | LGPL-2.1-or-later | https://www.gnupg.org/ftp/gcrypt/gnutls/v3.8/gnutls-3.8.9.tar.xz |
| Nettle 3.10.1 | LGPL-3.0-or-later or GPL-2.0-or-later | https://ftp.gnu.org/gnu/nettle/nettle-3.10.1.tar.gz |
| GMP 6.3.0 | LGPL-3.0-or-later or GPL-2.0-or-later | https://ftp.gnu.org/gnu/gmp/gmp-6.3.0.tar.xz |
| FreeType 2.13.3 | FreeType Licence | https://download.savannah.gnu.org/releases/freetype/freetype-2.13.3.tar.xz |
| MoltenVK 1.4.2 (Khronos' build) | Apache-2.0 | https://github.com/KhronosGroup/MoltenVK/tree/v1.4.2 |
| FFmpeg 8.0.1 (libavcodec, libavformat, libavutil, libswscale, libswresample; LGPL build, no GPL or nonfree parts) | LGPL-2.1-or-later | https://ffmpeg.org/releases/ffmpeg-8.0.1.tar.xz |$EXTRA

Build scripts: geproton-mac $(git -C "$ROOT" rev-parse HEAD).
SOURCES
