#!/bin/bash
# Record a DXMT release from .github/workflows/dxmt.yml as the build in use: writes dxmt/BUILD and unpacks it
# into dist/dxmt-dl/<release>, where scripts/add-dxmt.sh installs it from.
# Usage: scripts/record-dxmt.sh <release>   (e.g. dxmt-SomeoneIsWorking-76a1f93-d3d9)
set -eu
case "${1:-}" in -h|--help|"") sed -n 2,4p "$0" | sed 's/^# //'; exit 0;; esac
. "$(dirname "$0")/env.sh"
rel=$1
dl="$BUILD_ROOT/dist/dxmt-dl"
mkdir -p "$dl"
notes=$(gh release view "$rel" -R SomeoneIsWorking/geproton-mac --json body --jq .body)
# notes: "DXMT <repo>@<sha>, run <id>"
source=$(echo "$notes" | sed -n 's/^DXMT \([^@]*\)@\([0-9a-f]*\),.*/\1 \2/p')
run=$(echo "$notes" | sed -n 's/.*, run \([0-9]*\).*/\1/p')
[ -n "$source" ] && [ -n "$run" ] || { echo "can't read source and run from the notes of $rel: $notes" >&2; exit 1; }
gh release download "$rel" -R SomeoneIsWorking/geproton-mac -D "$dl" --clobber
sum=$(shasum -a 256 "$dl/$rel.tar.gz" | cut -d' ' -f1)
tar -xzf "$dl/$rel.tar.gz" -C "$dl"
rm -f "${dl:?}/${rel:?}.tar.gz"
(cd "$dl/$rel" && shasum -a 256 -c --quiet SHA256SUMS) || { echo "$rel: SHA256SUMS don't match" >&2; exit 1; }
d3d9=""
[ -f "$dl/$rel/x86_64-windows/d3d9.dll" ] && d3d9=" with d3d9=true"
{
  echo "# DXMT build in use (from .github/workflows/dxmt.yml$d3d9, recorded by scripts/record-dxmt.sh)"
  echo "source: $source"
  echo "run: $run"
  echo "release: $rel"
  echo "fetch: gh release download $rel -D dist/dxmt-dl"
  echo "sha256 $rel.tar.gz: $sum"
  echo
  echo "# SHA256SUMS inside the tarball"
  cat "$dl/$rel/SHA256SUMS"
} > "$ROOT/dxmt/BUILD"
echo "recorded $rel ($source) in dxmt/BUILD"
