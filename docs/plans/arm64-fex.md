# Native arm64 runner with FEX: x87 translated to the host's floating point

Status: direction chosen, research next, nothing built.

## The user's requests

The user, 2026-12-09 on the Mac:

- After Zuma's Revenge's D3D9 path was traced to the game's own x87 code under Rosetta 2
  (`docs/issues/zuma-d3d9-slow.md`): x87 code should be translated to the host CPU rather than
  emulated, even at a loss of precision.
- On FEX's 16 KB page problem: FEX can be modified to work around it.
- On the other macOS blockers below: acceptable, and running on arm64 is better since
  Rosetta is to be dropped anyway; none of it may be specific to Zuma.

## The problem

32-bit games built before SSE2 was the default do their float math on the x87 FPU
(`popcapgame1.exe`: about 58,800 x87 instructions, about 300 SSE). Rosetta 2 emulates x87 exactly
(80-bit), which is slow: an x87 multiply/add/sqrt/`fistp` loop ran 150x slower than the same loop in
SSE under this runner. Rosetta has no setting that trades precision for speed.

## The direction

The runner leaves Rosetta: Wine runs natively on arm64 macOS and x86 Windows code runs through FEX,
in the user's fork, with FEX's reduced-precision x87 mode (x87 operations as 64-bit doubles on the
host). DXMT stays the graphics path, built for arm64. Everything is general runner work: no game's
name, executable or behaviour appears in any code path; a game is only a test case.

FEX on macOS needs, from memory and not yet checked:

- Wine running natively on arm64 macOS, with FEX loaded as its x86 emulator
  (`libwow64fex.dll` for 32-bit, `libarm64ecfex.dll` for 64-bit through ARM64EC).
- 4 KB guest pages on 16 KB host pages (the user's call: modify FEX for it).
- macOS reserving register x18, which Windows' arm64 ABI uses for the thread block.
- JIT memory through `MAP_JIT` and per-thread write protection.
- No public way to turn on Apple silicon's TSO memory ordering, so FEX emits barriers instead.

## Open questions, before anything is built

- What exists already: native arm64 Wine on macOS, FEX on 16 KB pages, DXMT's `build-arm64ec.txt`.
- The gain, measured with general x87 and SSE benchmark programs (not one game's code) under FEX
  against Rosetta.
