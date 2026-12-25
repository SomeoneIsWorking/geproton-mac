# Goals

Why this project exists: Windows programs and games run on the user's Apple silicon Macs, on their own
and inside openSU, on a runner the user controls from source.

- **G001: Windows games run.** 32-bit and 64-bit games start, draw, sound and take input. A game is a
  test case; no code path knows a game's name.
- **G002: Direct3D and DirectDraw draw on Metal.** Through the user's DXMT fork. OpenGL is never in the path.
- **G003: The runner fits openSU.** A game draws inside openSU's window, and openSU finds, downloads and
  updates the runner by itself from this repo's releases.
- **G004: No Rosetta for the user.** They run the native arm64 runner, with x86 code translated by a dynamic recompiler inside
  Wine. The Rosetta runner is still built and offered to others (the user, 2026-12-25 on the Mac).
- **G005: It can be worked on from this Mac.** What needs Xcode is built on hosted Macs and fetched by checksum.

Constraints: no Apple Developer membership, no change to SIP or any security setting, fixes to other
projects live in the user's forks and go nowhere else unless the user asks.
