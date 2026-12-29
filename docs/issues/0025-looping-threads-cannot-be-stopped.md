---
id: 25
title: "A thread in a tight loop can't be stopped"
status: open
symptom: a .NET game may hang when its garbage collector stops the other threads
state_items: [S010]
tags: [fex, arm64, threads]
created: 2026-12-29
updated: 2026-12-29
---

# A thread in a tight loop can't be stopped

`tests/stop_loop.c` on the M2 with `wine-arm64-1f91ea0-fex-829c048-dxmt-114b699` (2026-12-29) stops a thread whose loop only jumps back
conditionally: the 32-bit build ends with error 5 (access denied), and the 64-bit build never gets the thread stopped in 20 s. The cause isn't
traced.
