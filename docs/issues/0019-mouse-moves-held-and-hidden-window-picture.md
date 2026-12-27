---
id: 19
title: "In openSU's window a game misses mouse moves, and its picture freezes while it plays on"
status: resolved
symptom: the frog in Zuma's Revenge doesn't turn after the mouse, and the picture freezes at intervals
state_items: [S010]
tags: [wine, runner, embed]
created: 2026-12-26
updated: 2026-12-27
---

# In openSU's window a game misses mouse moves, and its picture freezes while it plays on

Reported on the M2 on 2026-12-26 with Zuma's Revenge (openSU issue 583).

## Mouse moves

`win32u` holds plain mouse motion until a driver tells it to pass it on. winex11 and winewayland do, winemac didn't, so a game
got a move only with the next click. `macdrv_send_mouse_input` now marks every move to be passed on (Wine fork `e02c1e0`). The last
step of `tests/embed/client.py --cursor` fails before and passes after. In a hidden run of Zuma the position Windows held was
behind the pointer in 2929 of 7419 reads before and in none of 4448 after.

## The picture

openSU showed the layer context of the game's hidden window. Metal reported none of the frames drawn there as shown. A window
that Metal alone draws now has its layer in a context of its own (Wine fork `1f91ea0`, `embedPlaceMetal`), and Metal
reports about 75 of 100 frames a second shown on the 60 Hz display in play, with no second without any. OpenGL windows and
windows with anything beside the Metal view still go through the hidden window.

That the hidden window caused the freezes is likely, not proven: the old path gives no count of frames on the display to
catch one with, and a sample taken during a freeze showed the game still drawing.

In release `wine-arm64-1f91ea0-fex-829c048`. The player reports no freezes in openSU with both fixes (2026-12-26). `client.py --cursor` passed on the hosted build of the same Wine commit.
