---
id: 26
title: "Resident Evil 5 shows only black in openSU's window"
status: resolved
symptom: the launcher is gone, and the game that starts shows a black picture while it plays on
state_items: [S010]
tags: [wine, runner, embed, dxmt]
created: 2026-12-29
updated: 2026-12-29
---

# Resident Evil 5 shows only black in openSU's window

Reported on the M2 on 2026-12-29, on `wine-arm64-1f91ea0-fex-829c048-dxmt-114b699` with the launcher passed over.

The game does draw: a hidden run's frame dumps show the Capcom logo and then the title screen. The game paints its window once in
the ordinary way, and `macdrv_surface_flush` then hides the Direct3D view over it. Only OpenGL and Vulkan told the driver of their next
frame, so a Metal view stayed hidden for good. Fixed in the Wine fork, `b2711f27`: the view's layer brings it back with the next frame, and
the window keeps it on record, so a device reset doesn't add a second view.

Put into the Mac's installed runner on 2026-12-29. Seen by the user in openSU the same evening: the menus show, the movies are still black
(issue 27).

Asked for on 2026-12-29 on the Mac, during this work: MoltenVK only for games that use Vulkan themselves. The runner keeps
`libMoltenVK.dylib` for those. Resident Evil 5 draws through Metal, yet its log shows MoltenVK being loaded; what loads it isn't traced.
