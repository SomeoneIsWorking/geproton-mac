---
id: 21
title: "Direct3D 9 games drew past the display's rate, so motion was uneven"
status: resolved
symptom: the mouse in Zuma's Revenge isn't quite smooth on a 60 Hz display
state_items: [S010]
tags: [dxmt, runner, d3d9]
created: 2026-12-27
updated: 2026-12-27
---

# Direct3D 9 games drew past the display's rate, so motion was uneven

Reported on the M2 on 2026-12-27 with Zuma's Revenge (openSU issue 583): the mouse isn't quite smooth.

Cause: `d3d9_swapchain.cpp:Present` ignored the game's presentation interval and never waited for the display. Zuma, which asks not to
wait, drew 100 frames a second on a 60 Hz display. Metal reported 60 to 95 of them shown, varying from second to second.

`D3D9FramePacer` (DXMT fork `69135d6`) holds Present 0.2% under the display's rate and the layer follows the display's refreshes. The small
gap keeps finished frames from queueing: in a stand-alone Metal program a frame reached the display 26 ms after it was drawn, against 65 ms
with display sync alone. Games that ask not to wait are held too (`d3d9.paceFrames=False` lets them run). DirectDraw isn't held, since it presents
after every change to the primary surface.

`tests/d3d9/d3d9_pacing.c` in the fork fails before and passes after. In a hidden run of Zuma 60 of 60 frames a second are shown. Present to
display takes 20 to 55 ms, about 40 on average.

## What stays uneven

Zuma updates its world 100 times a second, so a frame on a 60 Hz display holds one update or two. In a run with the pointer going round at a
steady speed, 9 of 599 frames held none. The game's own `WaitForVSync` value changes nothing. Its pointer moves in the
same steps while the game draws it; with the registry value `CustomCursors=0` the game leaves the pointer to Windows.
Moves themselves arrive one by one and on time (a test window got each of 2419 moves, 3.6 ms apart as sent).

In release `wine-arm64-1f91ea0-fex-829c048-dxmt-69135d6`, whose hosted build passes `d3d9_pacing.c` (32 and 64-bit) and shows Zuma at 60 frames a second.
