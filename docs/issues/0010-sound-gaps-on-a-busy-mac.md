---
id: 10
title: "Sound has gaps while the Mac is busy"
status: resolved
symptom: a game's sound drops out for 5 to 180 ms when other programs keep the processor busy
state_items: [S001, S010]
tags: [wine, sound, runner]
created: 2026-12-25
updated: 2026-12-25
---

# Sound has gaps while the Mac is busy

Found in LIMBO on `wine-arm64-c1c2164`, M2, 2026-12-25: 11 silent holes of 5 to 176 ms in four minutes of play, all in the last
minute, while the Mac was busy. Each is a whole number of 256-frame buffers: the game's sound engine (Wwise) refills small
buffers from a thread of its own, and that thread was late.

`tests/sound_test.py --api stream --load 8` shows it without the game: four buffers of 256 frames, 23 ms, refilled as they
come back, with eight programs computing alongside. `--priority` sets the refilling thread's Windows priority.

Four causes:

- **The runner:** every wakeup of a Windows thread passes through `wineserver`, whose only thread ran at ordinary priority. A
  time-critical thread was as late as the server. `server/thread.c:init_threading` now gives it the highest fixed priority,
  63 (Wine `d4793dfe` on arm64, `f6a405f9` on Rosetta).
- **The arm64 driver's period:** newer Wine reports the device's own buffer, 512 frames or 10.67 ms, as the default period.
  XAudio2 mixes 10 ms at a time, so about every fifteenth period it mixed twice and took 20 ms from a game's 23 ms at once:
  the refilling thread's longest wait was 19 ms on a quiet Mac, 10 ms on Rosetta, whose older driver says 10 ms. The driver
  also set the device's buffer in the stream's sample rate, so each 44.1 kHz stream shortened the next one's period. It now
  says 10 ms, as Windows does, and converts (Wine `53d7a28d`, arm64 only).
- **The Rosetta driver's period:** it says 10 ms but left the device at its own 512 frames, 10.67 ms, so XAudio2 mixed twice
  in a row there too, 5 ms apart. A refilling thread of ordinary priority lost that race in 5 of 24 plays on
  `GE-Proton11-12-macos-13` and, once the server ran at 63, in 17 of 24. The driver now sets the device to 10 ms (Wine
  `7b66d974`): 24 of 24 pass, against 9 of 24 without it, taken in turn, 2026-12-25.
- **The test session:** macOS caps every thread of a background session at priority 20, below ordinary programs, so sound
  threads had no priority at all there. `tests/uncapped.py` now runs `sound_test.py` and `desktop_run.py` as an interactive
  launchd job. LIMBO's holes and the figures of issue 9 were taken with the cap.

The server's priority against sound lost, 2026-12-25: time-critical refilling thread, 8 programs computing, 6 plays each taken
in turn, the raise tried through an inserted library:

| Server's thread | arm64 | Rosetta | a wakeup there and back, arm64 / Rosetta |
|---|---|---|---|
| ordinary (31) | 206 ms in 6 of 6 plays | 15 ms in 4 of 6 | 20.7 / 25.7 us |
| highest fixed (63) | 10 ms in 2 of 6 | none | 20.8 / 25.5 us |
| realtime (97) | 4 ms in 1 of 6 | none | 23.4 / 28.5 us |

The realtime band helps no more and slows every request, so the server takes 63.

All of it together, the finished build against `wine-arm64-c1c2164`, 8 plays each in turn, 8 programs computing: 2166 ms lost in 8
of 8 plays before, 42 ms in 3 of 8 after. On a quiet Mac `tests/sound_test.py` passes 20 of 20 and the refilling thread never
waits longer than 12 ms.

LIMBO on that build, 2026-12-25: 134 s of play, no gap after the sound's fade-in.

Released for arm64 in `wine-arm64-53d7a28`. Released for Rosetta in `GE-Proton11-12-macos-14`:
30 of 30 plays right on a quiet Mac, 20 of 20 with 8 programs computing.
