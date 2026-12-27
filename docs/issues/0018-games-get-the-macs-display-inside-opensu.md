---
id: 18
title: "A game in openSU's window gets the Mac's display when the session was started before it"
status: resolved
symptom: the picture is squished, the cursor is off and can't reach the right side, find_monitor_from_path in the log
state_items: [S010]
tags: [wine, runner, embed]
created: 2026-12-26
updated: 2026-12-27
---

# A game in openSU's window gets the Mac's display when the session was started before it

Seen on the M2 on 2026-12-26 with Zuma's Revenge (openSU issue 583): a 1470x956 picture in a 1024x768 window.

openSU starts the prefix's Wine session ahead of the game (`fumarole prefix start`), without the embed socket. Two faults:

- The session's first process stores the displays for all others. That one had no openSU screen, so it stored the Mac's display,
  and the game took it. winemac now compares what is stored with openSU's screen once per embedded process, and
  replaces it when it differs (`macdrv_embed_check_displays`).
- Replacing it didn't take. `win32u` keeps a link to the current display source and updates it with `REG_OPTION_OPEN_LINK`,
  which the server ignored, so the link was followed and kept pointing at the Mac's source. Its monitor was gone by then, and
  the screen fell back to 1024x768. The server opens the link itself now (`server/registry.c`).

Fixed in the Wine fork, `95dbd3b` and `51b42ee`. `tests/embed/session_screen.py` fails before and passes after, in 32 and 64
bits. On a local build Zuma's window and picture are both 1280x769, the size of openSU's window, and clicks land where they are
aimed.

In release `wine-arm64-1f91ea0-fex-829c048`. `session_screen.py` passed on the hosted build of the same Wine commit, and the player's games in openSU have the right shape and cursor.
