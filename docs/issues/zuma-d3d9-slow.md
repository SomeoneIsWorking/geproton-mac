# Zuma's Revenge on its D3D9 renderer boots slowly and runs below 1 fps

Status: open.

The user, 2026-12-09 on the Mac, in openSU on GE-Proton11-12-macos-9, after the D3D8 change sent
Zuma's Revenge to its D3D9 renderer, reported a slow boot and under 1 fps, that the game wasn't in Hi-Res, and that the Hi-Res setting again doesn't stick but reverts.

## Known so far

- The game's own "Resource Loading Time" through `tests/desktop_run.py`: 63 s on -9 (285 s before
  DXMT built 32-bit with SSE), against 33.6 s on the old software path.
- The same runs saved about 1560 presents in the ~137 s after loading: about 11 fps in the test, not
  the 60 the software path reached.
