---
id: 24
title: "A 32-bit thread that sets its own registers loses the result register"
status: open
symptom: a 32-bit .NET Framework 4 game may crash after collecting garbage
state_items: [S010]
tags: [fex, arm64, threads]
created: 2026-12-29
updated: 2026-12-29
---

# A 32-bit thread that sets its own registers loses the result register

`tests/own_context.c` on the M2 with `wine-arm64-1f91ea0-fex-829c048-dxmt-114b699` (2026-12-29): the 32-bit build gets 0 in `eax` instead of
the value it set through `SetThreadContext` on its own thread, `ebx` and `esi` are right, and the 64-bit build passes. .NET Framework 4
resumes a 32-bit thread this way, so it may be part of issue 15. The cause isn't traced.
