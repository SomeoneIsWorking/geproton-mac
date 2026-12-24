#!/bin/bash
# Build and run tests/arm64/host_limits.c, a native program that prints what macOS lets an arm64 Wine do:
# first plain, then signed ad hoc with the custom-x18 entitlement, which needs no developer account.
# Usage: tests/arm64/build-host.sh
set -euo pipefail
case "${1:-}" in -h|--help) sed -n 2,4p "$0" | sed 's/^# \{0,1\}//'; exit 0;; esac
T=$(dirname "$0")
mkdir -p "$T/build"
clang -arch arm64 -mcpu=apple-m1 -mmacosx-version-min=26.4 -O2 -Wall -o "$T/build/host_limits" "$T/host_limits.c"
cp "$T/build/host_limits" "$T/build/host_limits_x18"
codesign -s - -f --entitlements "$T/x18.entitlements" "$T/build/host_limits_x18"
echo "== plain"; "$T/build/host_limits"
echo "== custom-x18 entitlement, signed ad hoc"; "$T/build/host_limits_x18"
