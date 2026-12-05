#!/bin/bash
# Fail when a Unix library or the loader of a Wine build imports a libSystem function weakly that
# Wine doesn't check for at run time: such a function exists in the build's SDK but maybe not in the
# oldest macOS the build runs on, and calling it there jumps to address 0.
# Usage: scripts/check-weak-imports.sh <wine-build-or-runner-dir>
set -eu
case "${1:-}" in -h|--help|"") sed -n 2,5p "$0" | sed 's/^# //'; exit 0;; esac
# Looked up before use: the availability check itself and os_sync_* (macOS 14.4+, used only when present);
# dispatch_once_f is in every macOS since 10.6 (DXMT and MoltenVK import it weakly).
ALLOWED='^_(_availability_version_check|os_sync_wait_on_address|os_sync_wait_on_address_with_timeout|os_sync_wake_by_address_any|dispatch_once_f)$'
bad=0
while read -r f; do
  file -b "$f" | grep -q 'Mach-O' || continue
  syms=$(nm -m "$f" 2>/dev/null | awk '/weak external/ && /from libSystem/ {print $(NF-2)}' | grep -vE "$ALLOWED" || true)
  [ -z "$syms" ] || { echo "$f: weak libSystem imports: $(echo $syms)" >&2; bad=1; }
done < <(find "$1" -type f \( -name '*.so' -o -name 'wine' -o -name 'wine.real' -o -name 'wineserver' -o -name '*.dylib' \))
[ $bad = 0 ] && echo "weak imports: ok"
exit $bad
