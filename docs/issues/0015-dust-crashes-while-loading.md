---
id: 15
title: "Dust sometimes crashes while loading and leaves a black screen"
status: investigating
symptom: IndexOutOfRangeException in LzxDecoder.Decompress on a worker thread, "starting debugger...", then a black screen for ever
state_items: [S005, S010]
tags: [fna, wine, runner]
created: 2026-12-26
updated: 2026-12-26
---

# Dust sometimes crashes while loading and leaves a black screen

Seen on the M2 on 2026-12-26 (openSU issue 570), on `wine-arm64-df571d4-fex-829c048`: 3 of 15 starts through openSU, all
three the first game start after openSU opened. 0 of 16 with `tests/desktop_run.py`. The game's files verify clean.

Two causes:

- The crash was FNA's. `LzxDecoder`'s constructor filled its static tables after other threads could see them. Dust's
  `Game1.LoadContent` hands `LoadInitContent` to a worker thread and at once loads content itself, so its first two
  decoders are made together. The second could read a half-filled `extra_bits` and leave `position_base` wrong until the
  game ended. `tests/content_threads.cs` does the same with the shipped `FNA.dll`: 6 wrong tables in 410 runs. FNA fork
  `527c958` has the type initializer fill them, 0 in 210, and gives each load its own header buffer.
- The hang was Wine's crash dialog, waiting behind the black screen. The Rosetta runner's `wine.inf` had it off, the
  arm64 one didn't. Wine fork `6257abe` turns it off: a crashing program (`tests/crash.c`) waited past 40 s, and ends in
  1 s with the setting.

Still to show: Dust itself through openSU, first start after openSU opens, with `wine-arm64-1f91ea0-fex-829c048`, which has both.
