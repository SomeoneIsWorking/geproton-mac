---
id: 9
title: "Sound through XAudio2 has gaps"
status: resolved
symptom: crackle or short dropouts in games that play sound through XAudio2, or stream it themselves in small buffers
state_items: [S001, S010]
tags: [wine, sound, runner]
created: 2026-12-24
updated: 2026-12-25
---

# Sound through XAudio2 has gaps

Found by `tests/sound_test.py` on `wine-arm64-09d6603`, M2, 2026-12-24: a two-second tone comes out unbroken through
waveOut, DirectSound and WASAPI, but XAudio2 loses 80 to 100 ms of it in about 13 gaps, in 32 and 64 bits alike.

Cause: `winecoreaudio.drv` told the program to send more from a timer (`unix_timer_loop`). The device took 432 frames every
9.8 ms, but the timer, meant to fire every 10.7 ms, came 7 to 27 ms apart, because macOS lets sleeps run late. Wine's
XAudio2 (`libs/faudio`) keeps 30 ms queued and ran empty.

The Rosetta runner's older Wine has the same timer, but it runs late only now and then there.

Fix, Wine `c1c21645` (branch `geproton-macos-arm64`) and `0648745d` (branch `geproton-macos`):

- The event follows the device: its callback counts the frames it takes and wakes the event thread each period.
  Periods that fall due together are signalled half a period apart, so a program that writes one a time misses none.
- XAudio2's mixing thread runs at time-critical priority, as DirectSound's and waveOut's already do.
- `AvSetMmThreadCharacteristics`, which newer engines use to ask for that, was a stub. It now raises the thread for the
  sound tasks (Audio, Capture, Playback, Pro Audio).

`WINECOREAUDIO_DUMP=<folder>` is the probe the test reads: each stream goes to a WAV file there, as the device gets it, and
the device plays silence.

Before and after, 2026-12-25, `tests/sound_test.py --api xaudio2 --api wasapi --repeat 6` on the M2, the driver alone changed:

| Runner | Timer | Device |
|---|---|---|
| arm64 | all 12 XAudio2 plays have 11 to 14 gaps | 24 of 24 plays unbroken |
| Rosetta, three rounds | 13 gaps in 2 of 72 plays, up to 45 ms | 1 gap of 17 ms in 72 plays, too few to call it better |

A rare single gap is left when the Mac is busy: XAudio2 has 30 ms to be woken in.

Released in `wine-arm64-c1c2164` (as downloaded, 24 of 24 plays unbroken over all four ways) and `GE-Proton11-12-macos-13`.

Recording goes through the same new code and is untested: opening the microphone asks the user for permission.
