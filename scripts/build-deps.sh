#!/bin/bash
# Build the host libraries Wine needs: x86_64 into build/deps (their configure tests run under Rosetta), or
# with "arm64" into build/deps-arm64.
# freetype (fonts), gmp + nettle + gnutls (schannel/bcrypt: TLS for curl-on-Schannel in games),
# MoltenVK (Vulkan on Metal; Khronos' prebuilt release, one slice), FFmpeg (LGPL, for winedmo:
# Media Foundation and DirectShow decoding, e.g. WMV). x86_64 needs nasm (brew install nasm).
# Usage: scripts/build-deps.sh [arm64]
case "${1:-}" in -h|--help) sed -n "2,7p" "$0" | sed "s/^# \{0,1\}//"; exit 0;; esac
set -eu
. "$(dirname "$0")/env.sh"
case "${1:-x86_64}" in
  x86_64) ARCH=x86_64 AS="arch -x86_64" HOST=--host=x86_64-apple-darwin PREFIX=$BUILD_ROOT/build/deps ;;
  arm64) ARCH=arm64 AS= HOST=--host=aarch64-apple-darwin PREFIX=$BUILD_ROOT/build/deps-arm64 ;;
  *) echo "unknown architecture: $1" >&2; exit 1 ;;
esac
SRC=$PREFIX-src
mkdir -p "$PREFIX" "$SRC"
export MACOSX_DEPLOYMENT_TARGET=11.0
export CC="${CCACHE:-} clang -arch $ARCH" CXX="${CCACHE:-} clang++ -arch $ARCH"
export CFLAGS="-O2 $PREFIX_MAP" CPPFLAGS="-I$PREFIX/include" LDFLAGS="-L$PREFIX/lib -Wl,-headerpad_max_install_names"
export PKG_CONFIG_LIBDIR=$PREFIX/lib/pkgconfig PKG_CONFIG_PATH=
JOBS=8

fetch() { # sha256 url... -> unpacked dir name on stdout. Each url is a mirror of the same file,
  # tried in turn until one gives the right checksum. Returns 1 if none does (set -e doesn't reach
  # into the $(fetch ...) that calls this, so every step returns its own failure).
  local sum=$1 f d url; shift
  f=$SRC/dl/$(basename "$1"); mkdir -p "$SRC/dl"
  if ! { [ -f "$f" ] && echo "$sum  $f" | shasum -a 256 -c - >&2; }; then
    rm -f "$f"
    for url in "$@"; do
      curl -fsSL --connect-timeout 20 --retry 2 -o "$f.part" "$url" \
        && echo "$sum  $f.part" | shasum -a 256 -c - >&2 && mv "$f.part" "$f" && break
      echo "fetch: $url failed" >&2; rm -f "$f.part"
    done
    [ -f "$f" ] || { echo "fetch: no mirror of $(basename "$f") worked" >&2; return 1; }
  fi
  d=$SRC/$(basename "$f" | sed -E 's/\.tar\.(gz|xz|bz2)$//')
  [ -d "$d" ] || tar -xf "$f" -C "$SRC" || return 1
  echo "$d"
}
built() { [ -f "$PREFIX/.done-$1" ]; }
mark() { touch "$PREFIX/.done-$1"; }

if ! built gmp; then
  d=$(fetch a3c2b80201b89e68616f4ad30bc66aee4927c3ce50e33929ca819d5c43538898 https://ftp.gnu.org/gnu/gmp/gmp-6.3.0.tar.xz https://ftpmirror.gnu.org/gmp/gmp-6.3.0.tar.xz)
  (cd "$d" && $AS ./configure $HOST --prefix="$PREFIX" --disable-static --enable-shared && make -j$JOBS && make install); mark gmp
fi
if ! built nettle; then
  d=$(fetch b0fcdd7fc0cdea6e80dcf1dd85ba794af0d5b4a57e26397eee3bc193272d9132 https://ftp.gnu.org/gnu/nettle/nettle-3.10.1.tar.gz https://ftpmirror.gnu.org/nettle/nettle-3.10.1.tar.gz)
  (cd "$d" && $AS ./configure $HOST --prefix="$PREFIX" --disable-static --disable-documentation --disable-openssl && make -j$JOBS && make install); mark nettle
fi
if ! built gnutls; then
  d=$(fetch 69e113d802d1670c4d5ac1b99040b1f2d5c7c05daec5003813c049b5184820ed https://www.gnupg.org/ftp/gcrypt/gnutls/v3.8/gnutls-3.8.9.tar.xz \
    https://mirrors.dotsrc.org/gcrypt/gnutls/v3.8/gnutls-3.8.9.tar.xz)
  (cd "$d" && $AS ./configure $HOST --prefix="$PREFIX" --disable-static --disable-doc --disable-tests --disable-tools \
      --without-p11-kit --without-idn --without-zlib --without-brotli --without-zstd --without-tpm --without-tpm2 \
      --with-included-libtasn1 --with-included-unistring --disable-cxx --disable-guile --disable-nls && make -j$JOBS && make install); mark gnutls
fi
if ! built freetype; then
  d=$(fetch 0550350666d427c74daeb85d5ac7bb353acba5f76956395995311a9c6f063289 https://download.savannah.gnu.org/releases/freetype/freetype-2.13.3.tar.xz \
    https://downloads.sourceforge.net/project/freetype/freetype2/2.13.3/freetype-2.13.3.tar.xz)
  (cd "$d" && $AS ./configure $HOST --prefix="$PREFIX" --disable-static --without-png --without-harfbuzz --without-brotli --without-bzip2 --with-zlib=yes && make -j$JOBS && make install); mark freetype
fi
if ! built moltenvk; then
  f=$SRC/dl/MoltenVK-macos-1.4.2.tar; mkdir -p "$SRC/dl"
  [ -f "$f" ] || curl -fsSL -o "$f" https://github.com/KhronosGroup/MoltenVK/releases/download/v1.4.2/MoltenVK-macos.tar
  echo "f95765a6229cb7b915990a2890ce12ebe36a730b021545d3d52ae69ce4c4024e  $f" | shasum -a 256 -c - >&2
  d=$SRC/moltenvk-1.4.2; rm -rf "$d"; mkdir -p "$d"
  tar -xf "$f" -C "$d" MoltenVK/LICENSE MoltenVK/MoltenVK/dynamic/dylib/macOS/libMoltenVK.dylib
  lipo -thin $ARCH "$d/MoltenVK/MoltenVK/dynamic/dylib/macOS/libMoltenVK.dylib" -output "$PREFIX/lib/libMoltenVK.dylib"
  codesign -s - -f "$PREFIX/lib/libMoltenVK.dylib"
  cp "$d/MoltenVK/LICENSE" "$PREFIX/MoltenVK-LICENSE"; rm -f "$f"; mark moltenvk
fi
if ! built ffmpeg; then
  # LGPL only (no --enable-gpl/nonfree), FFmpeg's own demuxers and decoders, no external libraries.
  # The checksum is of the ffmpeg.org tarball as first downloaded (its .asc not checked).
  d=$(fetch 05ee0b03119b45c0bdb4df654b96802e909e0a752f72e4fe3794f487229e5a41 https://ffmpeg.org/releases/ffmpeg-8.0.1.tar.xz)
  (cd "$d" && $AS ./configure --prefix="$PREFIX" --cc="$CC" --arch=$ARCH --extra-cflags="$CFLAGS" \
      --extra-ldflags="$LDFLAGS" --enable-shared --disable-static --disable-autodetect --disable-programs --disable-doc \
      --disable-network --disable-avdevice --disable-avfilter --disable-encoders --disable-muxers --disable-devices \
      --disable-filters --disable-debug && make -j$JOBS && make install); mark ffmpeg
fi
echo "deps in $PREFIX:"; ls "$PREFIX/lib"/*.dylib
