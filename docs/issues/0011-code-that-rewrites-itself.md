---
id: 11
title: "Programs that rewrite their own code run the old code on arm64"
status: resolved
symptom: on the arm64 runner a program that changes its own instructions, as copy protection and script engines do, goes on running the old ones
state_items: [S009, S010]
tags: [wine, fex, runner]
created: 2026-12-25
updated: 2026-12-25
---

# Programs that rewrite their own code run the old code on arm64

`tests/odd_code.c` shows it, in 32 and 64 bits: it writes a function, runs it, writes another over it and runs that.
Every way of rewriting that has no explicit flush ran the old code on `wine-arm64-53d7a28-fex-f6e7bb5`.

FEX notices a write to code it has translated by making the page read-only. Windows' pages are 4 KB, the Mac's 16 KB, and
Wine gives a Mac page every access any of its four Windows pages has, so the protection never took hold.

## The fix

- **Write trap (Wine `virtual.c`, FEX `InvalidationTracker`).** FEX asks Wine for a trap on the whole Mac page
  (`VmWineWriteTrapInformation`). A write there faults, FEX drops the translations of all four pages and opens the page.
- **Pages that hold code and busy data.** A tripped trap costs about 27 us, the same as Rosetta's. After 1000 trips in 200 ms
  FEX stops trapping the page and its code compares itself with memory before each block: 0.018 us a store, and that code
  runs 1.3 to 4.6 times slower.
- **Another thread's loop.** A thread inside translated code that has been dropped is told to leave it through FEX's suspend
  doorbell, which translated code reads at every block.
- **Another process's write.** `WriteProcessMemory` posts a notice to the target's work list. 64-bit x86 callers never
  posted one (the code was compiled out of kernelbase), and a target that made no system call never looked. A thread
  interrupted by another process now has its doorbell rung, and reads the list before it goes on in translated code. Whoever
  clears the doorbell reads the list: an earlier version cleared it in Wine's context switch, and 64-bit programs missed the
  write in 8 of 10 runs.
- **Faults.** Division by zero, guard pages, `int 2D`, unknown interrupts and running a page without execute permission now
  raise what Windows raises.

## Known gaps

`smoke.sh` lists them, so a new one fails it.

| Check | arm64 | Rosetta |
|---|---|---|
| code changed through a second mapping, no flush (`two_views`) | old code | old code |
| the same with a flush (`two_views_flushed`) | right | old code |
| hardware breakpoints (`debug_register`) | 64-bit: none | none |
| parity and auxiliary flags in an exception's context (`context_edited`) | 64-bit: lost | right |
| address of the last x87 instruction (`x87_address`) | not kept | not kept |
| code sharing a page with busy data (`data_same_page`) | right | right, 28 us a store |
| `WriteProcessMemory` on itself (`own_process_write`) and from outside (`from_outside`) | right | old code |
| `icebp` | right | wrong exception |

A system call that writes into a trapped page, such as reading a file over code, goes through without the trap noticing.

Released in `wine-arm64-1a76d2f-fex-abc1333`. As downloaded, M2, 2026-12-25: `from_outside` and `from_outside_paused` 60 of 60 in
both widths, all of `odd_code.c` 10 of 10, `smoke.sh` passes with `cpu_cost.c` unchanged (float 0.62 s), `sound_test.py` 20 of 20,
`dxmt_tests.py` 16 of 16. LIMBO and VVVVVV run on it (plan 7). No
protected game has been.
