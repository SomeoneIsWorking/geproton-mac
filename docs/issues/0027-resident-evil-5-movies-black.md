---
id: 27
title: "Resident Evil 5's movies are black"
status: open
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
