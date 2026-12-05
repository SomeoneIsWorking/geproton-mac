# Sourced by the build scripts. BUILD_ROOT holds src/, build/ and dist/ (default: this repo).
# A release is built with BUILD_ROOT on the build volume (scripts/build-volume.sh), so the paths
# compiled into the libraries name no home folder.
ROOT=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
BUILD_ROOT=${BUILD_ROOT:-$ROOT}
# Source paths recorded by __FILE__ and debug info.
PREFIX_MAP="-ffile-prefix-map=$BUILD_ROOT=/geproton-mac"
