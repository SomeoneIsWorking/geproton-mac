#!/bin/bash
# Build Xiph's Theora encoder for this Mac (libogg, libvorbis, libtheora at fna.pin's tags, static) into
# $BUILD_ROOT/dist/fna/host/theora-encode. encoder_example is compiled by hand: the examples Makefile puts its
# own getopt.h ahead of the system one, which clashes with macOS unistd.h. scripts/convert-xna-videos.sh uses it.
# Usage: scripts/build-theora-encoder.sh
set -eu
case "${1:-}" in -h|--help) sed -n 2,4p "$0" | sed 's/^# \{0,1\}//'; exit 0;; esac
. "$(dirname "$0")/env.sh"
S=$BUILD_ROOT/src/xiph; B=$BUILD_ROOT/build/xiph; P=$B/prefix; OUT=$BUILD_ROOT/dist/fna/host
mkdir -p "$S" "$B" "$OUT"; LOG=$B/build.log; : > "$LOG"
fetch() { # name -> checkout of its pinned tag in $S/<name>
  local line repo tag d=$S/$1
  line=$(sed -n "s/^$1: //p" "$ROOT/fna.pin"); repo=${line% *}; tag=${line#* }
  [ -d "$d/.git" ] || git clone -q --depth 1 --branch "$tag" "$repo" "$d"
  git -C "$d" checkout -qf "$tag"
}
fetch ogg; fetch vorbis; fetch theora
export CFLAGS="-O2 $PREFIX_MAP" PKG_CONFIG_PATH=$P/lib/pkgconfig
{
  cmake -S "$S/ogg" -B "$B/ogg" -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_SHARED_LIBS=OFF -DCMAKE_INSTALL_PREFIX="$P" -DINSTALL_DOCS=OFF \
    && cmake --build "$B/ogg" && cmake --install "$B/ogg"
  cmake -S "$S/vorbis" -B "$B/vorbis" -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_SHARED_LIBS=OFF -DCMAKE_INSTALL_PREFIX="$P" \
    -DCMAKE_PREFIX_PATH="$P" -DCMAKE_POLICY_VERSION_MINIMUM=3.5 && cmake --build "$B/vorbis" && cmake --install "$B/vorbis"
  (cd "$S/theora" && git clean -qxfd && PATH=/opt/homebrew/opt/libtool/libexec/gnubin:$PATH ./autogen.sh \
    && ./configure --prefix="$P" --disable-shared --enable-static --disable-oggtest --disable-vorbistest --disable-sdltest \
       --disable-spec --disable-doc --with-ogg="$P" --with-vorbis="$P" \
    && make -j8 -C lib \
    && cc -O2 $PREFIX_MAP -o encoder_example examples/encoder_example.c -Iinclude -I"$P/include" \
       lib/.libs/libtheoraenc.a lib/.libs/libtheoradec.a "$P/lib/libvorbisenc.a" "$P/lib/libvorbis.a" "$P/lib/libogg.a" -lm)
} >> "$LOG" 2>&1 || { tail -30 "$LOG"; exit 1; }
cp "$S/theora/encoder_example" "$OUT/theora-encode"
(cd "$S/theora" && git clean -qxfd)
"$OUT/theora-encode" 2>&1 | head -3 || true
