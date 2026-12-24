---
id: 5
title: "The embedded game's cursor drifts and judders"
status: investigating
symptom: cursor drift inside openSU
state_items: [S006]
tags: [runner]
created: 2026-12-09
updated: 2026-12-09
---

# The embedded game's cursor drifts and judders

Status: fixed in GE-Proton11-12-macos-8 (Wine `03e3fa1b`), waiting on the user's check by eye on the Air. openSU's record: issue 274; the agreed contract is in openSU's
`docs/plans/mac-wine-embed.md`.

Reported 2026-12-09 on the MacBook Air in openSU on GE-Proton11-12-macos-7: Zuma's cursor drifts
after maximizing openSU, and judders.

## Cause

`dlls/winemac.drv/cocoa_window.m`, the embed message handler: openSU sends both `mouse` (absolute)
and `relative` for each move while the game hides its cursor. winemac applied both, so each move
moved Wine's cursor twice (the judder). `mouse` posts only when the floored point differs from
`embed_cursor`, and `relative` didn't update it, so once the window scale passes 1 the relative
moves pile up (the drift). `relative` also dropped fractions (`intValue`).

## Fix, as agreed with openSU

openSU now sends `relative` in game-window points. winemac applies one per move: `relative` only
while Wine has the cursor captured (the state where native winemac switches to relative events),
`mouse` otherwise; an applied `relative` moves `embed_cursor` with it; fractions carry forward.
