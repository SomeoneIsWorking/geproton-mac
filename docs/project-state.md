# State

Current focus: S010 (plan 7, "The 4 GB window").

| ID | Capability | State | Evidence or gap | Goals |
|---|---|---|---|---|
| S002 | Direct3D 10 and 11 on Metal | verified | `tests/d3d11_device.c`, Tacklebox (plan 7) | G002 |
| S003 | Direct3D 8 and 9 on Metal | partial | the fork's tests pass, calls from two threads (issue 7) and queries (issue 8) included; issues 2, 3, 4 open | G002 |
| S004 | DirectDraw on Metal | verified | the fork's `tests/ddraw`; issue 1 | G002 |
| S005 | XNA games on FNA, with their videos | partial | Dust plays its splash, and on arm64 (`wine-arm64-df571d4-fex-829c048`) reaches its title screen with sound; the frame rate read on a prefix's first run is wrong (seen 2026-12-05 on the Rosetta runner) | G001 |
| S006 | Games draw inside openSU | partial | embedding verified on -2 and later; issue 5 awaits the user's check | G003 |
| S007 | openSU can fetch runner releases | verified | prereleases named as in plan 7, newest `wine-arm64-df571d4-fex-829c048`, installed in openSU on the M2 2026-12-25 | G003 |
| S008 | DXMT built without Xcode on this Mac | verified | release `dxmt-3cec9c1`, 2026-12-24: 12 of 12 test programs on the M2, output identical to the last local build (plan 8) | G005 |
| S009 | 64-bit programs on native arm64 | partial | x86-64 programs run on the M2 with Direct3D 8, 9 and 11 on Metal, 2026-12-24 (plan 7); Tacklebox's title at 120 fps for 1.2 times Rosetta's CPU time, the excess from memory order; input through openSU's socket works in the test program; sound as in S010 | G004 |
| S010 | 32-bit programs on native arm64 | partial | 2026-12-24 on the M2 without an entitlement: 16 of 16 DXMT programs, text, https and Vulkan, sound unbroken through four Windows interfaces (issue 9), steadier on a busy Mac since `wine-arm64-53d7a28` (issue 10), programs that rewrite their own code (issue 11), LIMBO played past its opening with picture, sound and keys, keys through openSU's socket, VVVVVV into its story, its menu at 116 fps; Guacamelee! from Steam at its title screen; x87 arithmetic 54 times as fast as under Rosetta (plan 7). Since `wine-arm64-df571d4-fex-829c048`: .NET Framework 4, Rosetta-made prefixes (issue 12), WMV and MP4 videos (issue 13). Recording and a copy-protected game untried | G004 |

## Comparison baseline

CrossOver and GE-Proton on Linux are what a game's behaviour is compared with. The Rosetta runner ended with
`GE-Proton11-12-macos-14` (the user, 2026-12-25: no Rosetta runners). Issues 2 to 5 were reported on it and are to be checked
on the arm64 one.
