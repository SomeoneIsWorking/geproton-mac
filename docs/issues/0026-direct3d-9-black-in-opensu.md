---
id: 26
title: "Resident Evil 5 shows only black in openSU's window"
status: open
symptom: the launcher is gone, and the game that starts shows a black picture while it plays on
state_items: [S010]
tags: [wine, runner, embed, dxmt]
created: 2026-12-29
updated: 2026-12-29
---

# Resident Evil 5 shows only black in openSU's window

Reported on the M2 on 2026-12-29, on `wine-arm64-1f91ea0-fex-829c048-dxmt-114b699` with the launcher passed over.

The game does draw: a hidden run's frame dumps show the Capcom logo and then the title screen. Its window holds two views, an empty one
below and the Metal one over it. `onlyMetalView` in the Wine fork's `cocoa_window.m` took a Metal view only with nothing beside it, so
the window fell back to its hidden window's layer context, the one that already lost frames in issue 19. The frontmost visible view is
now taken when it covers the rest.

Asked for on 2026-12-29 on the Mac, during this work: MoltenVK only for games that use Vulkan themselves. The runner keeps
`libMoltenVK.dylib` for those. Resident Evil 5 draws through Metal, yet its log shows MoltenVK being loaded; what loads it isn't traced.
