---
id: 6
title: "VVVVVV crashes at start on the Rosetta runner"
status: resolved
symptom: null read in the game right after its textures load
state_items: [S001, S003]
tags: [runner]
created: 2026-12-24
updated: 2026-12-24
---

# VVVVVV crashes at start on the Rosetta runner

Found 2026-12-24 on the M2 while comparing the arm64 Wine with Rosetta. `tests/desktop_run.py --exe VVVVVV.exe` on
GE-Proton11-12-macos-9 ends after about 13 s with exit 5 and no frame, the same with DXMT `3cec9c1` put in. The arm64 Wine runs the
same files at 116 fps.

Not a runner bug, found the same day. The test runs switched sound output off (`WINEDLLOVERRIDES=winecoreaudio.drv=`) to stay
silent, and the game doesn't cope with that: `VVVVVV.exe+0x680ce` sets the volume of eight sound voices through a pointer
that is null when its sound engine hasn't started. With sound on and the game's own volumes at 0 (`settings.vvv`) it runs at
119-120 fps on the same runner. Silence a test through the game's volume where it has one.
