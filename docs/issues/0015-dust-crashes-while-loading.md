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

Two problems:

- The crash. Suspected: FNA's `LzxDecoder` constructor fills its static tables (`extra_bits`, `position_base`) after
  other threads can already see them, so a second thread loading at that moment builds a wrong table that stays wrong
  until the game ends.
- The hang after it. The `opensu` session asks for Wine's crash dialog to be off (`ShowCrashDialog` 0 in `wine.inf`), as
  in openSU's other Wines, so a crashed game ends.
