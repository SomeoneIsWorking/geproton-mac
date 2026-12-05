#!/usr/bin/env python3
"""Fail if any file or link in a folder names this user or a path under /Users/.

Usage: scripts/check-paths.py <folder> <user-name>
"""
import os
import re
import sys

# DXMT is built on GitHub's macOS runners; its __FILE__ strings name that machine's checkout.
ALLOWED = b"/Users/runner/work/geproton-mac/"


def main() -> int:
    folder, user = sys.argv[1], sys.argv[2].encode()
    found, allowed, files = [], 0, 0
    for top, dirs, names in os.walk(folder):
        for name in names + dirs:
            path = os.path.join(top, name)
            if os.path.islink(path):
                data = os.readlink(path).encode()
            elif os.path.isfile(path):
                with open(path, "rb") as handle:
                    data = handle.read()
            else:
                continue
            files += 1
            if user.lower() in data.lower():
                found.append(f"{path}: names {user.decode()}")
            # Paths are stored as bytes or as UTF-16 (PE resources).
            for needle in (b"/Users/", "/Users/".encode("utf-16-le")):
                for match in re.finditer(re.escape(needle), data):
                    if data.startswith(ALLOWED, match.start()):
                        allowed += 1
                    else:
                        found.append(f"{path}: {data[match.start():match.start() + 100]!r}")
            if user.decode().encode("utf-16-le") in data:
                found.append(f"{path}: names {user.decode()} (UTF-16)")
    for line in found[:40]:
        print(line, file=sys.stderr)
    print(f"checked {files} files: {len(found)} bad, {allowed} CI paths allowed ({ALLOWED.decode()})")
    return 1 if found else 0


if __name__ == "__main__":
    sys.exit(main())
