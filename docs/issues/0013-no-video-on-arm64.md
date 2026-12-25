---
id: 13
title: "Games' WMV and MP4 videos don't play on the arm64 runner"
status: resolved
symptom: Dust ends at its splash video with "Media Foundation can't open this video (0xc00d36c4)"
state_items: [S005, S010]
tags: [wine, media, arm64]
created: 2026-12-25
updated: 2026-12-25
---

# No video on arm64

WineHQ's Wine 12 reads media files with FFmpeg (`winedmo`) but leaves decoding to `winegstreamer`, which needs GStreamer and
isn't built for macOS. `tests/media_decode.c` shows it on a two-second WMV and MP4 in `tests/media/`, both made with ffmpeg's
test pattern.

GE-Proton 11's `winedmo` holds the decoders, encoders, DirectShow filters and Windows Media reader too, under the class IDs of
`winegstreamer`. It is taken into the arm64 Wine whole, with the small changes around it in `mfsrcsnk`, `wmvdecod`, `wmadmod`,
`msmpeg2vdec`, `msauddecmft`, `ir50_32` and `wmvcore`, so both runners play media with the same code. Colour conversion and
resampling stay Wine 12's own.

Two defects came up on the way:

- 32-bit programs crashed or got "invalid argument". A 32-bit pointer needs the base of the 4 GB window added on the Unix
  side, which GE's code doesn't do because its runner keeps those programs at their own addresses. `client_ptr` in
  `winedmo/unix_private.h` does it.
- The sound of Dust's splash (15 s) jumped and ended at 29.5 s. GE's code took a frame stamped slightly before its packet for
  a time relative to that packet and added the packet's time to it. The step is gone (Wine fork, `139475a`), also
  from `geproton-macos` for the Rosetta runner's next build (`772f765`). `media_decode.c` now fails when a sample doesn't start
  where the one before ended. The two files in `tests/media/` hold one sound frame per packet and pass either way: ffmpeg's
  encoder can't write several, so this case needs a game's own file.

Released in `wine-arm64-df571d4-fex-829c048`: Dust shows 356 of its splash's 357 frames in 15.1 s, with sound.
