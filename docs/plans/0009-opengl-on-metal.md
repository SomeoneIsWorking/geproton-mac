---
id: 9
title: "OpenGL on Metal of the runner's own"
status: in-progress
created: 2026-12-29
updated: 2026-12-30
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

## First build and runs (2026-12-29, M2)

Fork branch `geproton-mac`: cc5676b plus `WINEMETALGL_DUMP_FRAMES_EVERY`. Built for arm64 with no error, core and Wine module.

- Its host tests: 144 of 144 pass. Its GPU tests: 468 pass, 20 fail, 1 hangs in Metal's compiler (`gpu_fragment_shader_barycentric_stages`).
  The failures are mostly 64-bit atomics, bindless and sparse textures, geometry shaders and many samplers in one shader. Causes not looked into.
- Slay the Spire, hidden, on runner f8bd443: reaches the main menu, whose picture is right, at about 58 frames a second on the 60 Hz display.
  The game's OpenGL calls take 1 ms of a frame at the median; the slowest hundredth of frames takes over 39 ms, cause unknown. No fight was played.
- Against macOS's OpenGL (2026-12-30, the main menu, one silent run each, 20 s): both 60 frames a second and the same picture. The game used
  5.9 s of processor time on WineMetalGL and 6.5 s on macOS's OpenGL, and 0.9 GB of memory against 1.3 GB. The later run on WineMetalGL had
  31 of 2464 frames over 25 ms; macOS's side has no per-frame times to compare with.
- A fight (2026-12-30, hidden, clicked through live): character choice, the opening, the map and two turns of a fight, all drawn right, and
  clicks land. 2541 frames, the ones held up by the frame dump left out: median 16.7 ms, 59 over 25 ms, OpenGL calls 1.9 ms at the median.
  Whether macOS's OpenGL has as many late frames is not known.
- openSU's window: the driver puts WineMetalGL's layer in a context of its own and sends that to openSU, as it does for DXMT
  (`embedPlaceMetal`), with no change to Wine. The picture in openSU itself has not been seen.
- Tests must not make a sound: `tests/embed/client.py` refuses a run whose sound folder is missing (the first runs played aloud).

## In the runner (2026-12-30)

- `scripts/add-opengl.sh` builds the pinned fork (`opengl` in `arm64.pin`) into `lib/winemetalgl`, as one `opengl32.dll` and its `opengl32.so`. A
  64-bit game gets it when `WINEDLLPATH_PREPEND` names that folder: Wine commit `dfd28798` searches those folders before its own. Nothing is
  copied into the prefix. Slay the Spire, hidden, runs on it with the variable and on macOS's OpenGL without.
- 32-bit programs get it always, as Wine's own libraries (`lib/wine`): Wine's OpenGL gives them no context on arm64 macOS, where the 32-bit
  address space starts at `0x7000000000`, so nothing working is replaced. The module needed the same base added to every pointer a 32-bit program
  passes, but not to the offsets OpenGL takes in the same arguments while a buffer is bound (fork commit `ddee1b67`).
- `tests/opengl_compute.c` (a 4.6 context and a compute shader) passes in 32 and 64 bits; macOS's OpenGL refuses the context.
  `tests/opengl_pointers.c` (pointers and offsets of arrays, indices and pixels) passes in both on WineMetalGL, and in 64 bits on macOS's OpenGL.

- openSU turns it on for the games its `assets/compatibility.json` lists with `"opengl": "metal"`, Slay the Spire first (openSU issue 656,
  commit 083128e76).

- Started by a hidden openSU, Slay the Spire's main menu is right (frame dump) at about 60 frames a second. Put into the Mac's installed
  runner f8bd443 the same day, ahead of the release. The user has not looked yet.

- Released as `wine-arm64-dfd2879-fex-829c048-dxmt-114b699` and installed on the Mac. On the release build both OpenGL tests pass in 32 and
  64 bits, and Slay the Spire and Zuma's Revenge (Direct3D 9) each hand over about 60 frames a second.

- A second game, Tiny and Big: Grandpa's Leftovers (Steam 205910), a 3D game with a 32-bit and a 64-bit program, started by a hidden openSU
  on the release: the title and the opening drive are drawn right in both, about 60 seconds each, no level played. The 64-bit one also starts on
  macOS's OpenGL, so it is not listed; its picture there was not looked at.

Next: the user's look at the picture in openSU, a choice for the player on a game's page (openSU issue 656), and a game that needs more than
OpenGL 4.1.
