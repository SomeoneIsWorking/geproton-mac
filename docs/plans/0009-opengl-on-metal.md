---
id: 9
title: "OpenGL on Metal of the runner's own"
status: in-progress
created: 2026-12-29
updated: 2026-12-29
---

# OpenGL on Metal of the runner's own

Asked for on 2026-12-29 on the Mac, when Slay the Spire showed only black in openSU: an OpenGL layer over Metal, as DXMT is for Direct3D ("OGLMT"). Asked for
again the same evening, firmly: it is wanted, not an idea to weigh.

Slay the Spire's black picture has another cause and doesn't wait for this: the arm64 Wine fork lacks the commit that hands an OpenGL
game's frames to openSU (`4939fcb52` of the old fork).

What it would bring: macOS's own OpenGL runs on Metal on Apple silicon, but stops at 4.1 core and 2.1 legacy and is deprecated. Games
that ask for more (4.2 to 4.6, or new features on an old context) can't start on it. No MoltenVK for games that don't use Vulkan
themselves, so Mesa's Zink over MoltenVK is out.

## What exists (looked up 2026-12-29)

- **WineMetalGL** (metalsharp/WineMetalGL, LGPL-3.0-or-later, first commit July 2026, version 4.9.1): OpenGL 1.0 to 4.6 on Metal with a
  Wine module, glslang and SPIRV-Cross for the shaders, neither Apple's OpenGL nor Vulkan underneath. Its readme claims nearly all of
  Khronos' conformance tests passed (with 22 % of the 4.6 ones reported as unsupported), and arm64 Wine with FEX, 32-bit programs included.
  None of that has been checked here.
- **Mesa** (MIT): no OpenGL driver on Metal. Its OpenGL front end and KosmicKrisp's shader compiler (`nir_to_msl`) could be joined by a new
  Gallium driver, a large piece of work. Zink on KosmicKrisp goes through Vulkan, which is ruled out.
- **MGL** (Apache-2.0): OpenGL 4.6 on Metal, incomplete by its own readme, last changed January 2026.

Chosen: WineMetalGL, handled as DXMT is: a fork under SomeoneIsWorking pinned by commit, built from source into the runner as a separate
library with its licence. None of its code is copied into this repository. Mesa is the way back if it falls short.

## Steps

1. Read the core, the Wine module and the build files; leave out the binaries it carries for single games.
2. Fork, build for arm64, and run an OpenGL test program and Slay the Spire hidden, against macOS's OpenGL for picture and frame time.
3. Its Metal pictures must reach openSU's window as DXMT's do (issue 19, `embedPlaceMetal`).
4. Choose it per game or for all, by what step 2 shows. A game that works on macOS's OpenGL must not get worse.

## Read so far (2026-12-29, upstream cc5676b, nothing built)

Fork: SomeoneIsWorking/WineMetalGL, its workflows off. Local clone `~/repo/winemetalgl` leaves out the per-game binaries.

- A search of the core for calls that start programs or open network connections finds none. The code generators start none either.
- The Wine module puts a view with its own Metal layer into the Wine window (`src/wine/unix/unix_window.m`), through `macdrv_functions`
  where the driver exports it. openSU's window needs that layer handed over, as `embedPlaceMetal` does for DXMT: to be written.
- `unix_x87.c` starts a helper program to speed up old maths under Rosetta. On arm64 it compiles to an empty function, so it can stay.
- Its own frame times are for x86-64 under Rosetta and small demos. Its docs disagree on whether arm64 Wine has been run.

## Audit before the first build (2026-12-29, cc5676b, asked for by the user)

Nothing found that speaks against building it. By reading and searching the source, not by running it:

- SPIRV-Cross, glslang, Mesa's tessellator and Khronos' registry match their upstream revisions except for 19 changed files. Their
  changes are about shaders; `spirv_msl.cpp` (about 1850 lines) and the project's own shader and drawing code were searched for system
  access, not read line by line.
- Building runs only its own generators, `git` for the version and glslang's header script. Nothing is downloaded.
- No network access, and no program started outside the tests (which start themselves again) and the Rosetta helper.
- It writes logs to `~/Library/Logs/WineMetalGL`, shader and pipeline caches to `~/Library/Caches/WineMetalGL`, and deletes only its own old
  files there. It reads `~/Library/Application Support/WineMetalGL/settings.conf` and a game's `winemetalgl.conf`, for `WINEMETALGL_*` names only.
- To know before shipping it: a crash handler that passes every fault on to Wine's, and, in `upscalegl.c`, replaced window and display calls
  inside the game (its imports are patched), which can upset copy protection.
