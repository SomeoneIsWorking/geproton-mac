#!/bin/bash
# Have a hosted Mac build a pushed commit of the DXMT fork, and make that build the runner's DXMT.
#   start <commit> [arm64]   makes the draft release dxmt-<short sha>[-arm64] and starts
#                            .github/workflows/dxmt.yml, which attaches the build to it
#   fetch <commit> [arm64]   once the run is done: downloads and checks that build into dist/dxmt-dl/
#   record <commit> [arm64]  fetch, then publish the release and write dxmt/BUILD (dxmt/BUILD-arm64), which
#                            scripts/add-dxmt.sh installs
# Usage: scripts/release-dxmt.sh start|fetch|record <commit> [arm64]
set -euo pipefail
case "${1:-}" in -h|--help|"") sed -n 2,8p "$0" | sed 's/^# \{0,1\}//'; exit 0;; esac
. "$(dirname "$0")/env.sh"
REPO=SomeoneIsWorking/geproton-mac
FORK=SomeoneIsWorking/dxmt
verb=$1
sha=$(gh api "repos/$FORK/commits/${2:?commit}" --jq .sha)
arch=${3:-x86_64}
case "$arch" in x86_64) suffix= ;; arm64) suffix=-arm64 ;; *) echo "unknown architecture: $arch" >&2; exit 1 ;; esac
name=dxmt-${sha:0:7}$suffix
dl=$BUILD_ROOT/dist/dxmt-dl
D=$dl/$name

fetch() {
  mkdir -p "$dl"
  gh release download "$name" -R "$REPO" -p "$name.tar.gz" -D "$dl" --clobber
  rm -rf "${D:?}"
  tar -xzf "$dl/$name.tar.gz" -C "$dl"
  rm "$dl/$name.tar.gz"
  "$ROOT/scripts/check-sums.sh" "$D"
  [ "$(cat "$D/SOURCE")" = "$FORK $sha" ] || { echo "$name says it is $(cat "$D/SOURCE"), not $FORK $sha" >&2; exit 1; }
}

case "$verb" in
  start)
    gh release view "$name" -R "$REPO" >/dev/null 2>&1 ||
      gh release create "$name" -R "$REPO" --draft --latest=false --title "$name" --target main \
        --notes "DXMT for the runner, built from $FORK@$sha by .github/workflows/dxmt.yml"
    gh workflow run dxmt.yml -R "$REPO" -f "commit=$sha" -f "arch=$arch" ;;
  fetch) fetch; echo "$D" ;;
  record)
    fetch
    gh release edit "$name" -R "$REPO" --draft=false --latest=false >/dev/null
    {
      echo "# DXMT build in use (built by .github/workflows/dxmt.yml, recorded by scripts/release-dxmt.sh record)"
      echo "source: $FORK $sha"
      echo "build: $name"
      echo "sums: $(shasum -a 256 "$D/SHA256SUMS" | cut -d' ' -f1)"
    } > "$ROOT/dxmt/BUILD$suffix"
    echo "recorded $name in dxmt/BUILD$suffix" ;;
  *) echo "unknown command: $verb" >&2; exit 1 ;;
esac
