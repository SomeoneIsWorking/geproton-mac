---
id: 28
title: "Resident Evil 5 crashes right after it saves"
status: resolved
symptom: the game closes by itself about a minute after it started, just after writing its save
state_items: [S010]
tags: [wine, runner]
created: 2026-12-29
updated: 2026-12-29
---

# Resident Evil 5 crashes right after it saves

Reported on the M2 on 2026-12-29, playing in openSU on `wine-arm64-1f91ea0-fex-829c048-dxmt-114b699` with the Mac driver
of issue 26. The main thread called address 0, 0.3 s after `FileWrite(.\savedata.bin)`, 64 s after the game's window opened. The game's own
crash handler ran (`Setting breakpad minidump AppID = 21690`). Which step in the menus led there isn't known yet.

Not this runner's fault: it is fumarole's (its issue 43). Its answer to the game's question about free cloud space was twice as wide as a game
of this age has room for, and overwrote the return address of the save step. Found with a hidden run that continues the saved game and a
memory dump at the crash. With the fix the same run goes on into the level.
