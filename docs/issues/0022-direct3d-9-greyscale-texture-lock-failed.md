---
id: 22
title: "Locking a greyscale Direct3D 9 texture failed, so Resident Evil 5 crashed after its logos"
status: resolved
symptom: Resident Evil 5 shows the Capcom and Dolby logos, then stops with a page fault at address 0
state_items: [S003, S010]
tags: [dxmt, d3d9]
created: 2026-12-29
updated: 2026-12-29
---

# Locking a greyscale Direct3D 9 texture failed, so Resident Evil 5 crashed after its logos

Found on the M2 on 2026-12-29, once fumarole could start the game (its issue 42).

Cause: `d3d9_image.cpp:D3D9Image::readRect` refused every format whose texels change on the way to Metal. L8, A8L8 and A4L4 are kept as
BGRA8, and the first plain lock of a dynamic texture reads it back from the GPU, so `LockRect` failed and the game wrote through the null
pointer it was given. The log says `d3d9: reading back a 50 image isn't handled`.

The DXMT fork (`24d305d`) turns the texels back on the way out (`D3D9ConvertRowsBack`). P8 stays refused, as its palette may have changed.

`tests/d3d9/d3d9_textures.c` in the fork locks and reads such textures back; it fails on `69135d6`.

Released in `wine-arm64-1f91ea0-fex-829c048-dxmt-114b699` on 2026-12-29. On that release the game reaches its title screen when a hidden
openSU starts it; the campaign hasn't been played.
