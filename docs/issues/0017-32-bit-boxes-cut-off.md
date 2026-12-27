---
id: 17
title: "Message boxes of 32-bit programs are cut off on arm64"
status: resolved
symptom: a 32-bit program's message box is too small, its text wraps out of sight and the button is cut off at the lower edge
state_items: [S010]
tags: [wine, runner]
created: 2026-12-26
updated: 2026-12-27
---

# Message boxes of 32-bit programs are cut off on arm64

Seen on the M2 on 2026-12-26 with Zuma's Revenge (issue 16), on `wine-arm64-df571d4-fex-829c048`: its box read only
"Can't find". A box with that text had 34 pixels inside, and its button ended at 58. 64-bit programs were right.

A 32-bit address needs the 4 GB window's base added before 64-bit code can use it (plan 7), and `wow64win` passed some on
as they were:

- `WM_NCCALCSIZE` with a plain rectangle, as every new window gets it. The call failed, and the window had no frame until
  something resized it. The box is measured before that.
- A control's private data, so static texts, buttons and edit fields lost the font they were given and drew in the
  wider system font.
- Also an icon's parameter, the present rectangle and a raw window position.

Fixed in the Wine fork, `f3389c0` (`wow64win/user.c`). `tests/window_frame.c` fails in 32 bits before and passes after. On a local
build the box is as in 64 bits: text 100 of 100 pixels, button inside.

In release `wine-arm64-1f91ea0-fex-829c048`: `tests/window_frame.c` passes in 32 and 64 bits.
