---
id: 8
title: The Mac runner work resumes, without Xcode on the Mac
status: in-progress
created: 2026-12-24
---

# The Mac runner work resumes, without Xcode on the Mac

Asked by the user, 2026-12-24 on the Mac: pick up the Wine, arm64, Proton and DXMT work that was
abandoned on 2026-12-10, with an agent of its own. Xcode is no longer installed on the Mac, which
makes DXMT harder to work on there. The ways round it the user named: build DXMT in CI, use
premade builds, or use DXVK instead.

Decisions that still hold: no Apple Developer membership, no change to SIP or any security setting,
no OpenGL, nothing specific to one game, and fixes to other projects go in the user's forks.

## Order

1. DXMT built in CI from the fork's `d3d9` branch, fetched by checksum, proven by the fork's own test
   programs against the last local build. CI keeps the fork's Direct3D 8/9 and DirectDraw, which no
   premade DXMT has. DXVK is the fallback.
2. The arm64 plan's first question (`0007-arm64-fex.md`): whether 32-bit and 64-bit Windows programs can
   run under a native arm64 Wine on this macOS without Apple's restricted entitlement, by what route
   and at what cost.
3. The rest of the arm64 plan, in an order chosen from that answer.

## Progress

- 2026-12-24: request recorded. The arm64 question is answered (`0007-arm64-fex.md`): 64-bit first, 32-bit
  later through a 4 GB window in the forks.
