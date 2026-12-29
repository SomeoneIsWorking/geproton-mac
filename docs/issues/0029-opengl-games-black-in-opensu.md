---
id: 29
title: "OpenGL games are black in openSU on the arm64 runner"
status: resolved
symptom: Slay the Spire's Windows version plays on under a black picture
state_items: [S010]
tags: [wine, runner, embed, opengl]
created: 2026-12-29
updated: 2026-12-29
---

# OpenGL games are black in openSU on the arm64 runner

Reported on the M2 on 2026-12-29 with Slay the Spire's Windows version: the log reached the main menu, the picture stayed black. AppKit
composites an OpenGL view from a private surface that isn't in the layer tree openSU shows. The old Wine fork copied each frame into an
IOSurface for that (`4939fcb52`), and the arm64 fork never got it. It has it now, `35ba5ceaf`
(`cocoa_opengl_embed.m`).

`WINEMAC_EMBED_FRAME_DUMP=<folder>` saves every 300th frame handed over. A hidden run shows the main menu, the right way up. Put into the
Mac's installed runner on 2026-12-29; how it looks in openSU waits for the user.
