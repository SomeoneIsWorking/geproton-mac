---
id: 23
title: "Direct3D 9 refused draws whose layout names a stream without a buffer, so Resident Evil 5's ground and sky were black"
status: resolved
symptom: in Resident Evil 5's benchmark people and some objects are drawn, but the ground, the sky and most buildings are black
state_items: [S003, S010]
tags: [dxmt, d3d9]
created: 2026-12-29
updated: 2026-12-29
---

# Direct3D 9 refused draws whose layout names a stream without a buffer, so Resident Evil 5's ground and sky were black

Found on the M2 on 2026-12-29 in the game's own benchmark, after issue 22 was fixed: 632478 `DrawIndexedPrimitive` calls failed with
`D3DERR_INVALIDCALL`, with shaders that other draws used without trouble.

Cause: `d3d9_renderer.cpp:D3D9Renderer::draw` returned an error when the vertex layout named a stream with no buffer set. Windows drivers
draw and give the shader zeros for it. The DXMT fork (`114b699`) binds one vertex of zeros to such streams, and its call log
(`DXMT_CALL_LOG`) now lists each draw's streams.

`tests/d3d9/d3d9_textures.c` in the fork draws one ("empty stream"); it fails on `24d305d`.

Released in `wine-arm64-1f91ea0-fex-829c048-dxmt-114b699` on 2026-12-29. On that release the game reaches its title screen when a hidden
openSU starts it; the campaign hasn't been played.
