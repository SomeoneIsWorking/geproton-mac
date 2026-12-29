# geproton-mac

## A fix to third-party code goes in the user's fork of it

When a fix belongs in a third-party project (Wine, DXMT, SDL, FNA, FAudio, FNA3D and the like), make it in the user's fork under SomeoneIsWorking and pin the fork's commit here. Don't work around a bug in the wrong layer because upstream won't take the patch. Some upstreams (SDL, FNA, FAudio) refuse AI-written contributions: that limits what goes upstream, not what the forks carry. Nothing from a fork goes upstream unless the user asks.

Use an existing fork when there is one. Forks keep one branch per project on top of an upstream release, e.g. SomeoneIsWorking/SDL `geproton-mac/release-3.4.22` (SDL 3.4.22, the version FNA pins), beside that fork's other projects' branches.

## Game test runs leave the desktop usable

A test run never goes full screen, grabs the display or takes focus (the user reported on 2026-12-08, on the Mac, that a test run turned the whole screen black and left no way to switch away from it). Run games in a Wine virtual desktop held behind the user's windows with `tests/desktop_run.py`, get the picture from the frame probe, never from the screen, and end each run by its PID once its frame is taken.

## Games are test cases for the runner

The user cares about geproton-mac, not about playing any one game (the user, 2026-12-09 on the Mac, said the interest is geproton-mac itself, not playing Zuma). A game's bug is reported as what it shows about the runner, and fixed in the runner. Don't offer ways to play a game, such as an older release or a setting that hides the problem.

## Running x86 code on arm64 is "translation" and "dynamic recompilation"

Use those two terms in replies and docs (the user, 2026-12-24 on the Mac): FEX is a dynamic recompiler, and what it does to a program is translation. Not "emulation", and not "in software", which suggests an interpreter.

## A tested build goes to the user at once

As soon as a runner put together on this Mac passes its test, install it in openSU's runners folder (`scripts/install-runner.sh`) select it in the user's openSU over its control channel when no game is running (`POST /settings` with `wineRunner`; openSU `docs/guide/environment.md`, Control channel), and tell the user its name (the user, 2026-12-29 on the Mac, had been told to wait for the hosted build of a runner already tested here). The hosted build is for the public release only, and the user never waits for it. When openSU starts, it goes back to the newest published release and deletes a hand-placed runner that has no date. So a copied runner's `.opensu-published` gets the current UTC time, in the form the releases use, and the draft is published as soon as its build succeeds.

It is tested the way the user starts it, through a hidden openSU, before the user is told it works.
