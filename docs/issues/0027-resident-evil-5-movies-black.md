---
id: 27
title: "Resident Evil 5's movies are black"
status: resolved
symptom: the menus show, and the movies play as a black picture
state_items: [S010]
tags: [wine, runner, video]
created: 2026-12-29
updated: 2026-12-29
---

# Resident Evil 5's movies are black

Reported on the M2 on 2026-12-29, once issue 26's fix let the game's picture through to openSU. The movies are WMV files
(`nativePC_MT/movie/*.wmv`) played through `wmvcore`. A hidden run's frame dumps are all black between the logos and the title screen, about
12 s, so it shows without openSU.

The movies are WVC1 in ASF. Wine asks FFmpeg for the `vc1_asftorcv` filter, which FFmpeg 8.0.1 as built for the runner doesn't have, so the
decoder got pictures without their start codes and gave none back. `wm_reader.c` then answered "the next of any stream" from one stream until
it ran dry, so sound and pictures came apart.

Wine fork `f8bd443c`: `unix_demuxer.c` adds the start codes itself when the filter is missing, and `reader_GetNextSample` gives the earliest
sample over all streams. `tests/wmv_frames.c` on the game's movie: 0 pictures before, 406 after (FFmpeg alone counts 409), sound and pictures
in time order. A hidden run of the game shows the movie's pictures.

Released in `wine-arm64-f8bd443-fex-829c048-dxmt-114b699` on 2026-12-29; the test program and the hidden game run pass on the hosted build.
