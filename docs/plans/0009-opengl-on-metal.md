---
id: 9
title: "OpenGL on Metal of the runner's own"
status: in-progress
created: 2026-12-29
updated: 2026-12-29
---

# OpenGL on Metal of the runner's own

Asked for on 2026-12-29 on the Mac, when Slay the Spire showed only black in openSU: an OpenGL layer over Metal, as DXMT is for Direct3D ("OGLMT"). Asked for
again the same evening, firmly: it is wanted, not an idea to weigh.

Slay the Spire's black picture has another cause and doesn't wait for this: the arm64 Wine fork lacks the commit that hands an OpenGL
game's frames to openSU (`4939fcb52` of the old fork).

What it would bring: macOS's own OpenGL runs on Metal on Apple silicon, but stops at 4.1 core and 2.1 legacy and is deprecated. Games
that ask for more (4.2 to 4.6, or new features on an old context) can't start on it. No MoltenVK for games that don't use Vulkan
themselves, so Mesa's Zink over MoltenVK is out.

First step: find which games in the library need more than macOS's OpenGL gives, and what exists under a permissive licence. Nothing is
looked up or built yet.
