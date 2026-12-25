---
id: 14
title: "A thread started in another program can hang on arm64"
status: resolved
symptom: on a busy Mac, a program that allocates memory in another one and starts a thread there waits for ever (child_process64.exe, "failed step run a thread")
state_items: [S010]
tags: [wine, fex, runner]
created: 2026-12-25
updated: 2026-12-25
---

# A thread started in another program can hang on arm64

`tests/child_process.c` failed once on GitHub Actions. With every core busy it hung 3 times in 40 here.

A program that changes another one's memory queues a message for it before the change and one after. Wine passed each on as
it was read. FEX takes the lock that guards its threads on "before" and releases it on "after" (`BTCpuNotifyMemoryAlloc`),
so a thread that read only the first and went to sleep kept the lock, and each new thread waited for it.

Wine now passes both on together, once "after" is there (Wine fork, `ad9e809`, `wow64/syscall.c` for 32-bit programs and
`ntdll/signal_arm64ec.c` for 64-bit ones). 200 of 200 runs passed on a busy Mac. `tests/arm64/smoke.sh` runs it 60 times
that way.

Released in `wine-arm64-df571d4-fex-829c048`: 60 of 60 passed on GitHub Actions.
