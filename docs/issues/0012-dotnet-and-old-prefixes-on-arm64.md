---
id: 12
title: ".NET Framework 4 does not install on the arm64 runner, and 32-bit programs die in a Rosetta-made prefix"
status: open
symptom: a Windows .NET or XNA game never opens a window on the arm64 runner; LIMBO closes at once in a prefix GE-Proton made
state_items: [S005, S010]
tags: [wine, fex, dotnet, prefix]
created: 2026-12-25
updated: 2026-12-25
---

# .NET Framework 4 and Rosetta-made prefixes on arm64

Both seen on the M2 with `wine-arm64-1a76d2f-fex-abc1333`, through `tests/desktop_run.py`.

## .NET Framework 4.0 does not install

Dust: An Elysian Tail (236090, Windows build) in a new prefix, with `fna/` copied from the x86_64 runner. fumarole runs
Steam's `dotNetFx40_Full_x86_x64.exe /q /norestart` first, and it never ends: no frame after 400 s.
The 64-bit `mscorsvw.exe` (NGen's worker) dies with "internal error in the .NET Runtime", exit code 80131506. Just before,
`map_fixed_area` and `allocate_virtual_memory` report "out of memory" for 0x20000 bytes at 0x20000. `winedbg --auto` and the
installer then wait. Whether the refused low address causes the crash is not known.

The arm64 release has no `fna/` folder either, so XNA games also need that added once .NET runs.

## A Rosetta-made prefix

LIMBO (48000, 32-bit) in a prefix made by `GE-Proton11-12-macos-9` ends at once: "virtual_setup_exception stack overflow 1104
bytes", exit code 0. In a prefix the arm64 runner made it runs with picture and sound. The cause is not known.
