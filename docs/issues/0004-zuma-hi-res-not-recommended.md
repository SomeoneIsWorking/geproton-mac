---
id: 4
title: "Zuma's Revenge drops Hi-Res back to low resolution"
status: investigating
symptom: Hi-Res setting reverts
state_items: [S003]
tags: [runner]
created: 2026-12-09
updated: 2026-12-09
---

# Zuma's Revenge calls Hi-Res "not recommended" and drops back to low resolution

Status: fixed in GE-Proton11-12-macos-9, waiting on the user's check on the Air. openSU's record: issue 273, `docs/issues/zuma-hi-res-not-recommended-mac.md`.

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
  (`docs/plans/0006-d3d9-metal.md`, milestone 9). Done in DXMT fd9dcc0 (with c1ee8ff, 043854c);
  `add-dxmt.sh` installs `d3d8.dll`.

## Measured with the fix, 2026-12-09 on the Mac

`tests/desktop_run.py 3620` for 90 s with `WINEDEBUG=+loaddll` and `DXMT_LOG_LEVEL=trace`:

- DXMT's `d3d8.dll` loads (with the `d3d9.dll` it imports) for the card test and unloads after it.
- `Test3D\Warning` is "" (was "Unsupported video card: Apple M2"), `FailureReason` "".
- The card counts as supported now, so after its five Direct3D 7 test scenes the game switches to its
  own D3D9 renderer on DXMT's `d3d9.dll`. It makes no more DirectDraw calls (no `Blt`/`Flip`).
- That renderer shows nothing: one probe frame in ~75 s, entirely black, and no d3d9 warning.
  Then traced: not black but loading, 285 s by the game's own "Resource Loading Time", spent in
  Rosetta's x87 emulation. DXMT efa11cc builds 32-bit with SSE float math: loading 88 s, then the
  hi-res widescreen title in 3D, `HiRes` 1 after the run, `Test3D\Warning` "".
