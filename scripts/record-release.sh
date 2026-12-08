#!/bin/bash
# Record a release from .github/workflows/<component>.yml as the build in use: writes <component>/BUILD and
# unpacks it into dist/<component>-dl/<release>, where scripts/add-<component>.sh installs it from.
# Usage: scripts/record-release.sh dxmt|dxwrapper <release>   (e.g. dxmt dxmt-SomeoneIsWorking-76a1f93-d3d9)
set -eu
case "${1:-}" in -h|--help|"") sed -n 2,4p "$0" | sed 's/^# //'; exit 0;; esac
. "$(dirname "$0")/env.sh"
component=$1
rel=${2:?release name}
case "$component" in dxmt|dxwrapper) ;; *) echo "unknown component: $component" >&2; exit 1;; esac
dl="$BUILD_ROOT/dist/$component-dl"
mkdir -p "$dl"
notes=$(gh release view "$rel" -R SomeoneIsWorking/geproton-mac --json body --jq .body)
# notes: "<name> <repo>@<sha>, run <id>"
source=$(echo "$notes" | sed -n 's/^[^ ]* \([^@]*\)@\([0-9a-f]*\),.*/\1 \2/p')
run=$(echo "$notes" | sed -n 's/.*, run \([0-9]*\).*/\1/p')
[ -n "$source" ] && [ -n "$run" ] || { echo "can't read source and run from the notes of $rel: $notes" >&2; exit 1; }
gh release download "$rel" -R SomeoneIsWorking/geproton-mac -D "$dl" --clobber
sum=$(shasum -a 256 "$dl/$rel.tar.gz" | cut -d' ' -f1)
tar -xzf "$dl/$rel.tar.gz" -C "$dl"
rm -f "${dl:?}/${rel:?}.tar.gz"
(cd "$dl/$rel" && shasum -a 256 -c --quiet SHA256SUMS) || { echo "$rel: SHA256SUMS don't match" >&2; exit 1; }
how="from .github/workflows/$component.yml"
[ -f "$dl/$rel/x86_64-windows/d3d9.dll" ] && how="$how with d3d9=true"
{
  echo "# $component build in use ($how, recorded by scripts/record-release.sh)"
  echo "source: $source"
  echo "run: $run"
  echo "release: $rel"
  echo "fetch: gh release download $rel -D dist/$component-dl"
  echo "sha256 $rel.tar.gz: $sum"
  echo
  echo "# SHA256SUMS inside the tarball"
  cat "$dl/$rel/SHA256SUMS"
} > "$ROOT/$component/BUILD"
echo "recorded $rel ($source) in $component/BUILD"
