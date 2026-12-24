---
id: 3
title: "Zuma's Revenge on its D3D9 renderer boots slowly and runs below 1 fps"
status: open
symptom: slow boot, below 1 fps
state_items: [S003]
tags: [runner]
created: 2026-12-09
updated: 2026-12-10
---

# Zuma's Revenge on its D3D9 renderer boots slowly and runs below 1 fps

Status: open, cause unknown. The read-back cost in d3d9 is fixed (DXMT fccf1d6) and the test runs'
1 s stalls were the frame probe's (DXMT 3cec9c1). The user's below-1-fps isn't reproduced, and the
Hi-Res revert isn't checked yet.

The user, 2026-12-10 on the Mac, rejected the earlier claim that a slow Rosetta causes these
problems. Rosetta is not the cause: the test runs reach 27-29 fps on the same Rosetta, and the
x87 figure below is a microbenchmark, never tied to the user's run. "Whose cost it is" stays as
measurements only; its conclusion is withdrawn.

The user, 2026-12-09 on the Mac, in openSU on GE-Proton11-12-macos-9, after the D3D8 change sent
Zuma's Revenge to its D3D9 renderer, reported a slow boot and under 1 fps, that the game wasn't in Hi-Res, and that the Hi-Res setting again doesn't stick but reverts.

## Known so far

- The game's own "Resource Loading Time" through `tests/desktop_run.py`: 63 s on -9 (285 s before
  DXMT built 32-bit with SSE), against 33.6 s on the old software path.
- The same runs saved about 1560 presents in the ~137 s after loading: about 11 fps in the test, not
  the 60 the software path reached.

## What the game asks of d3d9 (DXMT 7d4dac5's trace, 2026-12-09 on the Mac)

`DXMT_LOG_LEVEL=trace` logs, once a second, the d3d9 calls per present and the time in each. On
the title screen ("Click to continue"), per present: about 285 `DrawPrimitive`, each after a
`IDirect3DVertexBuffer9::Lock` with `NOOVERWRITE` (DISCARD about 3 times a frame when the ring
wraps), 7 `SetRenderTarget`, 1 `StretchRect` and 2 `GetRenderTargetData` of the 960x600 render
target into system memory. No d3d9 call fails.

- `GetRenderTargetData` was the cost in d3d9: 26.8 s of 144 s in one run, 9.8 ms a call (single
  calls up to 1.25 s while loading). It read the whole level back into the render target's own
  CPU copy through a newly allocated CPU-placed buffer, then copied it again into the destination.
- The rest of each frame is outside d3d9 (d3d9 took 12-19 ms of the 70-80 ms frames). The game's
  own copies into its locked vertex buffer take 0.9 ms a frame in a quiet second and up to 1.2 s
  in others, and d3d9's read-back copies stall the same way. The stalls fit this Mac's memory
  pressure: 16 GB, 10.4-11 GB of swap in use, other programs holding
  most of it compressed, and the game resident at 80-210 MB of a 485 MB footprint while running.
  `vm_stat` during play: about 11,000 decompressions and 12,600 compressions a second.
- "The drawable isn't it: the encode thread waits 0.1-6.5 ms a present for one" was wrong: that
  figure came from a frame four presents back and was averaged over a second, so one 1.1 s stall
  read as 19 ms a present. The stall was the frame probe's, below.
- Loading varies with the memory state too: 37.5 s to 79.8 s across runs of the same build.

## Fix

DXMT fccf1d6 (`D3D9Image::readRect`, `D3D9CommandStream::readTexture`): a GPU-to-CPU copy reads the
rectangle straight into the destination, through one read-back buffer kept by the command stream.
Measured with the trace: 3.0 ms a `GetRenderTargetData`, 7.8-10.5 ms in d3d9 a present.

`tests/desktop_run.py 3620` without the trace, presents counted from the frame probe after loading:

| build | path | loading | title fps |
|---|---|---|---|
| efa11cc (-9) | embedded | 67.7 s | 9.7 |
| fccf1d6 | embedded | 64.1 s | 17.2 |
| fccf1d6 | plain | 37.5 s | 12.2 |

Embedded and plain are in the same range, so openSU's embedding isn't what's slow in these runs.

Those test fps were held down by the frame probe itself; see the next section.

## Where each command chunk's time goes (DXMT 9da50f9's trace, 2026-12-09 on the Mac)

With `DXMT_LOG_LEVEL=trace` the queue now times every chunk from commit to the CPU seeing it
finished (queued, encoding and the drawable wait inside it, Metal commit until complete with the
GPU time inside it, status checks, reset) and the d3d9 trace logs them each second, splits each
GPU wait by the stages of the chunk it waited for, and times pipeline and shader builds.

- The 0.3-1.2 s read-back waits were the encode thread stuck on one chunk for 1.0-1.25 s, about
  every 60 presents: the present chunk, inside `Presenter::encodeCommands`, which also runs the
  frame probe. The probe's first CPU read of each newly allocated buffer the GPU had copied a
  frame into took 1.0-1.1 s (`ms ... converting 1007-1127` in its log line), on the encode thread.
  The game's next `GetRenderTargetData` waits behind it. fccf1d6 fixed the same thing for d3d9's own
  read-back. `FrameDump` now keeps its buffer for the next capture: 4-5 ms after the first.
- The two wait accounts that disagreed (607 ms a present as a step, 4.4 ms as the queue's
  `sync_interval`) were both the same wait, counted in different seconds: the step in the second it
  ended, the frame statistic at the next present. The trace now times every wait as a step when it
  ends and no longer prints the frame statistics (the drawable one came from four frames back).
- With the probe fixed, after loading: d3d9 is 9.3% of the wall time (8.2 s of 88 s), the encode
  thread at most 11% busy, the GPU at most 9%, chunks 0.2 ms to encode, read-backs about 1 ms each,
  pipeline compiles a few ms in all. At 35 presents a second, 4.5 ms of each 28.6 ms frame is in
  d3d9 (2.1 ms the two read-backs, 1.2 ms the draws). The other 90% is the game's own code.

`tests/desktop_run.py 3620`, no trace, `WINEDEBUG=+debugstr`, fps from the probe's presents 600 on:

| DXMT | loading | title fps |
|---|---|---|
| fccf1d6 | 39.2 s | 15.9 |
| fccf1d6 | 38.1 s | 18.5 |
| 3cec9c1 | 38.0 s | 27.3 |
| 3cec9c1 | 40.5 s | 29.0 |

The game runs the same: the difference is the probe no longer stopping it. Loading was 38-41 s in
all of today's runs.

Recycling a vertex buffer's discarded allocations (as d3d11's `DynamicBuffer` does) was measured and
dropped: 16.5 against 17.1 fps, inside the noise.

## Hi-Res

- `compat_AppVidMemory` (compat.cfg's `IsHiResSupported` needs 92) comes from DirectDraw: the game
  calls `IDirectDraw2::GetAvailableVidMem` (popcapgame1.exe 0x5be010), and DXMT's ddraw reports
  512 MB.
- The registry holds `HiRes`=1, `PreHiRes`=0, `NeedsConfirmation`=1: a Hi-Res switch that was never
  confirmed. The game's "Are these new settings acceptible? They will revert automatically in %d
  seconds..." dialog counts down in its update loop (0x486820), so at below 1 fps the user can't
  click Yes in time and it reverts. The test runs start at 960x600 (low-res art) and can't click,
  so whether Hi-Res sticks once confirmed at speed is still the user's check.

## Open

- The user's below-1-fps in openSU isn't reproduced: the same build runs the title at 27-29 fps
  here. To check: the user's run with `DXMT_LOG_LEVEL=trace` (the game log in
  `$TMPDIR/openSU/games/`) gives the per-present breakdown, and play past the title screen, which
  the test runs can't reach.

## Whose cost it is, 2026-12-09

- While the user's game ran in openSU on -9: 38% of memory free, the game at 99% CPU with 138 MB
  resident, the busy thread almost entirely in one Rosetta runtime routine (`sample`, three times).
  So it is computing, not paging. `libRosettaRuntime` has no symbols, so the routine can't be named.
- DXMT's own draw path is cheap in 32-bit: 2000 textured `DrawPrimitiveUP` quads a frame, a texture
  switch per quad, run at 80 fps (99 in 64-bit).
- The same game, Wine and Rosetta with Wine's own d3d8 and d3d9 (wined3d over OpenGL) in a throwaway
  runner copy, the card test passed by an empty dated `aticfx32.dll` added for that run and removed:
  the D3D9 renderer didn't finish loading in 150 s and `trace:fps` read 0.00 fps.
- popcapgame1.exe does its float math on the x87 FPU: about 58,800 x87 instructions against about
  300 SSE scalar ones in its disassembly. A 32-bit loop of x87 multiply, add, square root and
  `fistp` runs 150 times slower than the same loop in SSE under the runner (7.4 s against 48 ms for
  20 million rounds), the same at every x87 precision setting, so d3d9's precision control (which
  DXMT doesn't set) wouldn't change it. Caveat: a microbenchmark, not the game's own loop.
- Withdrawn 2026-12-10 (see Status): this inferred the cost was the game's own 32-bit code under Rosetta, not DXMT. The software
  path did far less of that work. What in the game's code is slow isn't traced: its copies are SSE2
  (`movdqa`), not x87; it has 85 x87 `fistp` float-to-integer conversions.
