# x87 code translated to the host's floating point

Status: design recorded, nothing built.

The user, 2026-12-09 on the Mac, after Zuma's Revenge's D3D9 path was traced to the game's own x87
code under Rosetta 2 (`docs/issues/zuma-d3d9-slow.md`): x87 code should be translated to the host
CPU rather than emulated, even at a loss of precision.

## The problem

32-bit games built before SSE2 was the default do their float math on the x87 FPU
(`popcapgame1.exe`: about 58,800 x87 instructions, about 300 SSE). Rosetta 2 emulates x87 exactly
(80-bit), which is slow: an x87 multiply/add/sqrt/`fistp` loop ran 150x slower than the same loop in
SSE under this runner. Rosetta has no setting that trades precision for speed.

## The direction

x87 operations become 64-bit double operations on the host, as FEX's reduced-precision x87 mode
does. Under Rosetta that means rewriting a program's x87 code as SSE2 scalar-double code on the x86
side, which Rosetta then translates to native floating point. The other route, FEX itself, needs
Wine running natively on arm64 macOS (16 KB pages against Windows' 4 KB) and is not this runner.

The user, 2026-12-09 on the Mac, on FEX's 16 KB page problem: FEX can be modified to work around it.
FEX on macOS needs more than the page size (from memory, not yet checked): Wine running natively on
arm64 macOS; macOS reserving register x18, which Windows' arm64 ABI uses for the thread block; JIT
memory through `MAP_JIT` and per-thread write protection; and no public way to turn on Apple
silicon's TSO memory ordering, so FEX would emit barriers instead.

## Open questions, before anything is built

- Where the rewrite happens: at PE load (finding code by disassembly from entry points and
  relocations) or on first execution; how jumps into the middle of rewritten code, self-modifying
  code and the FPU control and status words are handled.
- How the x87 register stack maps to SSE registers and memory across branches.
- The gain first: rewrite only the hottest x87 function of one game by hand and measure it.
