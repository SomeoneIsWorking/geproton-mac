---
id: 6
title: "VVVVVV crashes at start on the Rosetta runner"
status: open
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

What the logs show: the Direct3D 9 device is created and textures are allocated, then the game reads through a null
pointer at `VVVVVV.exe+0x680ce` (`mov (%esi,%eax),%ecx`, both 0). `tests/d3d9/d3d9_triangle.c` passes on the same runner and
prefix. The cause isn't known. Tried without Steam and with sound output off on both runners.
