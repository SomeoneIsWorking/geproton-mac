---
id: 20
title: "A game's shader reads one pixel of its second picture where it should read all of it"
status: resolved
symptom: Zuma's Revenge fills the display with plain blue around a frog-shaped hole when a new level opens
state_items: [S003]
tags: [dxmt, d3d9]
created: 2026-12-26
updated: 2026-12-27
---

# A game's shader reads one pixel of its second picture where it should read all of it

Reported on the M2 on 2026-12-26 with Zuma's Revenge (openSU issue 583).

The game draws the change of level with fixed-function vertices and a pixel shader that reads two textures: the frog-shaped hole and
the finished score screen. `D3D9Renderer::buildKey` in DXMT's `d3d9_renderer.cpp` wrote a texture coordinate only for the stages that
the fixed-function pipeline samples. The game leaves stage 1 disabled, so the shader got 0,0 for the score screen everywhere: its blue corner.

Fixed in the DXMT fork, `ca7df2d`: with a pixel shader every coordinate the vertices carry is written. "ff vs second coord" in
`tests/d3d9/d3d9_shaders.c` read black before and passes after, and a hidden run of the game shows the hole opening over the score screen.
`DXMT_CALL_LOG` now lists each draw's textures, coordinates, shaders and constants, which is how it was found.

In release `wine-arm64-1f91ea0-fex-829c048`: the shader test passes, and a hidden run of the game shows the hole opening over the score screen.
