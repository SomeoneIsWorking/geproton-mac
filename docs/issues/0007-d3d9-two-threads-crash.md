---
id: 7
title: "Direct3D 9 games that load on a second thread crash"
status: resolved
symptom: the game quits by itself soon after its first frame, not every time
state_items: [S003, S010]
tags: [dxmt, runner]
created: 2026-12-24
updated: 2026-12-24
---

# Direct3D 9 games that load on a second thread crash

Found 2026-12-24 on the M2: Guacamelee! on the arm64 Wine quit in about 2 launches of 5 right after its first frame, an access
violation in DXMT's `d3d9.dll` on its encode thread, setting a pipeline with no encoder open.

Cause: a program that creates its device with `D3DCREATE_MULTITHREADED` may call it from any thread, and Direct3D makes the
calls take turns. DXMT's `d3d9` ignored the flag, so two threads wrote the same command stream. Its `d3d8` had the lock
already. The Rosetta runner's DXMT had the same code.

Fixed in DXMT `7dcef47`: every method of the device and its objects goes through `D3D9Method` (`src/d3d9/d3d9_calls.hpp`), which
takes the device's lock when the flag is set. Programs without the flag take no lock.

Proof: `tests/d3d9/d3d9_threads.c` in the fork, one thread loading textures while another draws, crashed 6 runs of 6 before and
passes 6 of 6 after, 32-bit and 64-bit. It is part of `tests/dxmt_tests.py`.
