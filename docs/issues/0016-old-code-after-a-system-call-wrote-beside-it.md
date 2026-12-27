---
id: 16
title: "Zuma's Revenge can't find bass.dll on arm64"
status: resolved
symptom: a small box "Can't find bass.dll." over a black screen, with the file in the game's folder; LoadLibrary fails with error 998
state_items: [S010]
tags: [wine, fex, runner]
created: 2026-12-26
updated: 2026-12-27
---

# Zuma's Revenge can't find bass.dll on arm64

Seen on the M2 on 2026-12-26 (openSU issue 580), on `wine-arm64-df571d4-fex-829c048`. `bass.dll` is packed. Its unpacker
crashed on the way, and the game takes any failure to load for a missing file.

The unpacker writes `jmp`s over its own finished code. FEX went on running the code it had translated before:

- The unpacker calls `VirtualProtect`, which writes the old protection beside its code, into a page FEX has trapped (issue 11).
- Wine's `virtual_handle_fault` opened the page for that write and told nobody.
- FEX traps a page only when it first translates code in it, so the page stayed open and the `jmp`s went unnoticed.

Wine now lifts the trap properly and puts the page on the process's own list of changed memory, with the thread's doorbell
rung, as it does for another process's write (`notify_trapped_write` in `ntdll/unix/virtual.c`, Wine fork `474ae52`). FEX
drops the page's translations before it runs more code there.

`tests/syscall_write.c` shows it in 32 and 64 bits: old code before, new code after. On a local build of the fix `bass.dll`
loads, `odd_code.c` is unchanged, `cpu_cost.c` passes, and Zuma's Revenge draws 660 frames with
`tests/desktop_run.py 3620`.

In release `wine-arm64-1f91ea0-fex-829c048`: `odd_code.c` is unchanged, `syscall_write.c` passes in 32 and 64 bits, and Zuma's Revenge plays a level and goes into the next.
