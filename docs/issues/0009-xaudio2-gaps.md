---
id: 9
title: "Sound through XAudio2 has gaps"
status: open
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

Fix, Wine `c9990fd1` (branch `geproton-macos-arm64`):

- The event follows the device: its callback counts the frames it takes and wakes the event thread each period.
- XAudio2's mixing thread runs at time-critical priority, as DirectSound's and waveOut's already do.
- `AvSetMmThreadCharacteristics`, which newer engines use to ask for that, was a stub. It now raises the thread for the
  sound tasks (Audio, Capture, Playback, Pro Audio).

`WINECOREAUDIO_DUMP=<folder>` is the probe the test reads: each stream goes to a WAV file there, as the device gets it, and
the device plays silence.
