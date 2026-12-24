# geproton-mac

## A fix to third-party code goes in the user's fork of it

When a fix belongs in a third-party project (Wine, DXMT, SDL, FNA, FAudio, FNA3D and the like), make it in the user's fork under SomeoneIsWorking and pin the fork's commit here. Don't work around a bug in the wrong layer because upstream won't take the patch. Some upstreams (SDL, FNA, FAudio) refuse AI-written contributions: that limits what goes upstream, not what the forks carry. Nothing from a fork goes upstream unless the user asks.

Use an existing fork when there is one. Forks keep one branch per project on top of an upstream release, e.g. SomeoneIsWorking/SDL `geproton-mac/release-3.4.22` (SDL 3.4.22, the version FNA pins), beside that fork's other projects' branches.

## Game test runs leave the desktop usable

A test run never goes full screen, grabs the display or takes focus (the user reported on 2026-12-08, on the Mac, that a test run turned the whole screen black and left no way to switch away from it). Run games in a Wine virtual desktop held behind the user's windows with `tests/desktop_run.py`, get the picture from the frame probe, never from the screen, and end each run by its PID once its frame is taken.

## Games are test cases for the runner

The user cares about geproton-mac, not about playing any one game (the user, 2026-12-09 on the Mac, said the interest is geproton-mac itself, not playing Zuma). A game's bug is reported as what it shows about the runner, and fixed in the runner. Don't offer ways to play a game, such as an older release or a setting that hides the problem.

## Debug with a test program, not by relaunching a game

When a game shows a runner bug, write a small program that does what the game does (the same calls, threads and flags), make it fail, and debug and prove the fix on that (the user, 2026-12-24 on the Mac, objected to one game being launched over and over). The program stays in the tests. The game is launched once at the end to confirm.

## Running x86 code on arm64 is "translation" and "dynamic recompilation"

Use those two terms in replies and docs (the user, 2026-12-24 on the Mac): FEX is a dynamic recompiler, and what it does to a program is translation. Not "emulation", and not "in software", which suggests an interpreter.
