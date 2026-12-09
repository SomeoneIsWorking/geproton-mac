# Zuma's Revenge calls Hi-Res "not recommended" and drops back to low resolution

Status: open. openSU's record: issue 273, `docs/issues/zuma-hi-res-not-recommended-mac.md`.

The user, 2026-12-09 on the MacBook Air, in openSU on GE-Proton11-12-macos-7: Zuma's options say
"Hi-Res mode is not recommended for your machine, and could cause problems... Do you wish to enable
it anyway?" Enabling it anyway didn't work: the setting reverted on its own.

## Cause

The game takes its card identity from Wine's own `d3d8.dll`, which is wined3d over OpenGL. Its
adapter identifier says description "Apple M2", vendor 1002, device 6810 and driver
`aticfx32.dll`, a file that isn't in the system folder.

PopCap's card test (`popcapgame1.exe` 0x5bc280) supports a card when the driver file named in
System32 is dated 2002 or later, or else when the description contains "nvidia", "radeon" or
"ati ". Neither holds, so it stores `Test3D\Warning` = "Unsupported video card: Apple M2" and the
game runs in software DirectDraw (`IDirectDrawSurface1::Blt`/`Flip`, measured in DXMT's trace).
At each start it forces Hi-Res off unless Hi-Res is supported, 3D is supported and the game is in
3D (`Forcing hi-res off...`, 0x47b931), so the choice reverts.

Measured with `scratch/d3d9/adapter_probe.c`-style probes (32-bit, through `desktop_run.py`).

## Fix

- DXMT `4d2243b`: d3d9 (and ddraw, which copies it) reports `winemetal.dll`, a dated file, as its
  driver; `d3d9_triangle.c` checks the file. This is right for D3D9 games, but doesn't change Zuma,
  which asks D3D8.
- The fix at the owner: D3D8 through DXMT's d3d9 core instead of wined3d over OpenGL
  (`docs/plans/d3d9-metal.md`, milestone 9).
