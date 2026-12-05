#!/bin/bash
# Give an XNA game's WMV videos the Ogg Theora copies FNA plays: <name>.ogv beside each <name>.wmv
# under <content-dir> (FNA's video reader looks for that name), or only the files named. A copy
# already there is kept. ffmpeg decodes the picture into a named pipe, so no raw video lands on disk;
# theora-encode (scripts/build-theora-encoder.sh) encodes. Needs ffmpeg. Exits 1 on the first failure.
# Usage: scripts/convert-xna-videos.sh <content-dir> [file.wmv...]
set -eu
case "${1:-}" in -h|--help|"") sed -n 2,7p "$0" | sed 's/^# \{0,1\}//'; exit 0;; esac
# In a runner (fna/tools/) the encoder sits beside this script; in the repo it's in dist/fna/host/.
here=$(cd "$(dirname "$0")" && pwd)
if [ -x "$here/theora-encode" ]; then ENC=$here/theora-encode
else
  . "$here/env.sh"; ENC=$BUILD_ROOT/dist/fna/host/theora-encode
  [ -x "$ENC" ] || { echo "no $ENC; run scripts/build-theora-encoder.sh" >&2; exit 1; }
fi
dir=$1; shift
if [ $# -eq 0 ]; then
  files=(); while IFS= read -r f; do files+=("$f"); done < <(find "$dir" -iname '*.wmv' | sort)
else files=("$@"); fi
tmp=$(mktemp -d); trap 'rm -rf "$tmp"' EXIT
for f in "${files[@]}"; do
  case $f in /*) ;; *) f=$dir/$f ;; esac
  out=${f%.*}.ogv
  [ -s "$out" ] && { echo "kept $out"; continue; }
  # Sound goes to a file: a WAV written to a pipe has zero sizes in its header, which the encoder
  # reads as empty. Bitexact drops the LIST chunk, which its parser can't skip. A few minutes of
  # 16-bit stereo is tens of MB. The picture goes through the pipe.
  rm -f "$tmp/v.y4m" "$tmp/a.wav"; mkfifo "$tmp/v.y4m"
  ffmpeg -nostdin -loglevel error -i "$f" -vn -ac 2 -c:a pcm_s16le -map_metadata -1 -fflags +bitexact -flags:a +bitexact -f wav -y "$tmp/a.wav"
  ffmpeg -nostdin -loglevel error -i "$f" -an -pix_fmt yuv420p -f yuv4mpegpipe -y "$tmp/v.y4m" &
  vp=$!
  # Quality 0-10: video 7 and audio 4 keep these short clips close to the source.
  "$ENC" -v 7 -a 4 -o "$out.part" "$tmp/a.wav" "$tmp/v.y4m" 2> "$tmp/enc.log" || { cat "$tmp/enc.log" >&2; kill $vp 2>/dev/null; exit 1; }
  wait $vp
  mv "$out.part" "$out"
  echo "$out: $(du -h "$out" | cut -f1)"
done
