---
id: 8
title: "LIMBO stops at a shader error, then crashes for want of a GPU query"
status: resolved
symptom: a "Pixel shader error E5000" box at start; past it, a black frame and a crash
state_items: [S003, S010]
tags: [wine, dxmt, runner]
created: 2026-12-24
updated: 2026-12-24
---

# LIMBO stops at a shader error, then crashes for want of a GPU query

LIMBO (48000, 32-bit, Direct3D 9), 2026-12-24 on the M2 with fumarole `24130c6`, which serves its Steam interface. Two
gaps, neither special to it:

1. Wine's shader compiler refused `MinFilter = linear;` in a `sampler_state`: `linear`, `point` and `texture` are keywords
   too, and it took them only in other spellings. Fixed in Wine `09d66039` (`libs/vkd3d`, `hlsl.l`): inside a state block they
   are plain names. The Rosetta runner's Wine had the same fault, 7 of the 13 variants wrong, fixed in `a8b906b7`.
   `tests/shader_names.c` compiles 13 variants; Microsoft's own `d3dcompiler_43.dll` gives the expected answers.
2. DXMT's `IDirect3DDevice9::CreateQuery` was a stub that returned no object. LIMBO doesn't check and reads through null.
   The fork's `d3d9_query.cpp` serves GPU events, visible pixels and timestamps, and `tests/d3d9/d3d9_queries.c` checks them.
3. Found by that test: a count over three or more render passes lost its first pass. Metal clears the result at the offset
   named when counting is disabled, and DXMT's `bumpVisibilityResultOffset` always named offset 0. It now names the offset
   the pass counted into. A bare Metal program showed the same, 500 of 500 wrong with offset 0 and 0 with the pass's own.

Points 2 and 3 are DXMT `53774642`. Shown 2026-12-24 on both runners, 32- and 64-bit: counts over 1, 2, 3 and 5 passes 0 of
1000 wrong each, `tests/dxmt_tests.py` 16 of 16, and on arm64 the query test repeated 40 times without a failure.

LIMBO on the published builds, 2026-12-24, one run each: `GE-Proton11-12-macos-12` and `wine-arm64-09d6603` show its title,
Return starts the game, and its opening scene draws until the run is ended at 100 s. Walking is unseen: the right key was
sent while the boy was still getting up. A test window gets that key with its scan code, hold and release.
