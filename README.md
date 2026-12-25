# geproton-mac

GE-Proton's Wine built for macOS on Apple Silicon: an x86_64 Wine (new WoW64, so 32-bit games
run without 32-bit host code) running under Rosetta 2, with winemac.drv for windows and input.

Base: GE-Proton11-12 (proton-ge-custom tag), its `wine` submodule (ValveSoftware/wine
`fda79a58`) and `wine-staging`.

The source is the `geproton-macos` branch of
[SomeoneIsWorking/wine](https://github.com/SomeoneIsWorking/wine/tree/geproton-macos), pinned by sha
in `wine.pin`: `fda79a58`, one commit holding the unchanged result of GE's own
`patches/protonprep-valve-staging.sh` section 2 (`01480fd6`), then the macOS layer, one commit each.
A change to Wine is a commit on that branch and a new sha in `wine.pin`. The commit ids below name
them.

## Build

    scripts/prep-wine.sh        # fetch the pinned Wine into src/wine and run its generators
    scripts/build-deps.sh       # x86_64 gmp, nettle, gnutls, freetype into build/deps
    scripts/build-wine.sh       # configure (first run) and make into build/wine
    scripts/package-runner.sh   # self-contained runner in dist/GE-Proton11-12-macos-x86_64, with DXMT and licences
    scripts/install-runner.sh   # clone it into openSU's runners folder (no extra disk space)

Each takes `--help`. Sources go in `src/` and builds in `build/`, both gitignored; `BUILD_ROOT`
moves them and `dist/` elsewhere.

A release is built on a throwaway volume, so that no home folder is compiled into it (source paths
are mapped with `-ffile-prefix-map`; the libraries' configured paths are the volume's), and is
packed by a script that refuses a tarball naming this user or a path under `/Users/`:

    scripts/build-volume.sh create
    export BUILD_ROOT=/Volumes/geproton
    scripts/build-deps.sh && scripts/prep-wine.sh && scripts/build-wine.sh && scripts/package-runner.sh
    scripts/archive-runner.sh
    scripts/build-volume.sh remove   # after the release is uploaded

GitHub Actions does the same without using this Mac: make a draft release, then
`gh workflow run wine-rosetta.yml -f release=<draft>` builds the pinned Wine, attaches the tarball and runs the smoke test.

Needs from Homebrew: `llvm` and `lld` (PE compiler and `llvm-dlltool`; no MinGW), `bison`,
`flex`, `autoconf`.

## What doesn't build on macOS, and what was done

All of GE-Proton11-12's Wine patches apply. These spots fail to compile on macOS and are guarded
in Wine commit `a697408a`:

| Where | Why it fails | macOS behaviour |
|---|---|---|
| `ntdll/unix/fsync.c`, `server/fsync.c` `futex_wake` | `__NR_futex` is Linux | returns ENOSYS; fsync is never on (its support check is already Linux-only) |
| `ntdll/unix/ntsync_tmp.h`, `server/ntsync_tmp.h` | Linux uapi `<linux/types.h>` | header empty, so the `NTSYNC_IOC_*` paths compile out |
| `ntdll/unix/loader.c` | glibc `<malloc.h>`, `mallopt(M_PERTURB)` | skipped outside glibc |
| `ntdll/unix/signal_x86_64.c` `set_thread_teb` | `arch_prctl(ARCH_SET_GS)` | no-op; on macOS GSBASE is switched to the TEB on entry to PE code |
| `win32u/vulkan.c` signaller thread | `gettid()` | `pthread_threadid_np` (only used in log lines) |
| `win32u/opengl.c` | fullscreen-hack framebuffer surface is defined inside the EGL block but used outside it | without EGL: inert stand-ins, never created |
| `winedmo/media-converter/media-converter.h` | uses `pthread_mutex_t` without `<pthread.h>` | include added |
| `amd_ags_x64/unixlib.c` | libdrm / amdgpu | without `xf86drm.h`: reports no AMD devices |
| `ntdll/unix/system.c` `fill_cpu_override` | calls sysfs helpers that only exist under `#ifdef linux` | stubs: no performance-core hints for `WINE_CPU_TOPOLOGY` |

### Rosetta 2: 32-bit/64-bit mode switches (Wine commit `560052ff`)

New WoW64 switches a 32-bit thread into 64-bit code for every system call and Unix call
(`wow64cpu` `syscall_32to64`, `unix_call_32to64`), and back, with far jumps (`ljmp`). Under Rosetta
2 a far jump between the two code segments sometimes leaves the thread in the old mode, so 64-bit
code runs decoded as 32-bit or the other way round (WineHQ bug 60494). In Snakebird that showed up
as Mono's heap turning invalid right after `mono.dll` loads, a 32-bit thread crashing at address 0
in 64-bit mode, and a 32-bit stack overflow inside `ntdll`. It happens in upstream Wine 11.0 too, so
it's not a GE patch. The patch enters 64-bit code with a far call (`lcall`) and returns with
`lretq` through a frame just below the 32-bit stack pointer, the approach of CrossOver's hack 20760
(CodeWeavers, LGPL); the code here is written fresh against GE's `wow64cpu`.

Measured with `scripts/fumarole-runs.sh` (Snakebird title menu): before, 0 of 4 launches reached
it (and 0 of 1 on upstream 11.0); after, 5 of 5 from the build tree and 3 of 3 from the packaged
runner, about 15 s each. (Correction, same day: those runs had Wine's audio switched off in that
prefix, `HKCU\Software\Wine\Drivers` `Audio=""`, left over from ruling audio out. With audio on,
the game also needed Wine commit `833b0381`; see below.)

### DXMT needs a window hook from winemac.drv (Wine commit `1b6a6d4b`)

DXMT's `winemetal.so` finds the macOS driver's Metal helpers through `dlsym(RTLD_DEFAULT,
"macdrv_functions")`. Wine builds its Unix libraries with hidden symbols, so the lookup failed
("Failed to create metal view, it seems like your Wine has no exported symbols needed by DXMT"), and
DXMT aborted. DXMT also reads the window data in Wine 8's layout, and since Wine 9 a window only
has a client view once a GL or Vulkan surface exists. The patch exports the table, with a
`get_win_data` that returns Wine 8's layout and creates the client view the way winemac's own Vulkan
path does.

### Start-up hang in the microphone check (Wine commit `833b0381`)

At start-up winmm asks every audio endpoint whether it supports a format, and winecoreaudio answered
that for the microphone by building an input AudioUnit. On this Mac (macOS 26, built-in microphone)
attaching the device to an input unit blocks forever in coreaudiod, and a plain native program doing
the same blocks too, so a game that never records hung before its first frame. That was Snakebird
under openSU on a fresh prefix. The patch answers the capture format question from the requested
format and an AudioConverter test, which is the same decision the stream setup makes, so only a game
that actually opens a capture stream touches the microphone. `tests/audio_probe.c` opens the default
speaker or microphone and times each step.

### DirectDraw games stay black with 3D acceleration (Wine commit `e6431b52`)

Zuma Deluxe with 3D acceleration on (DirectDraw 7 on wined3d over OpenGL) showed a black window. It
never swaps: DirectDraw presents by drawing into the swapchain's front buffer, which wined3d does
into GL_FRONT followed by `glFlush()`. macOS never shows GL_FRONT of a layer-backed GL view, only
what a swap puts there, and reads it back as black. On macOS the patch draws the front buffer into
GL_BACK and swaps where other platforms flush. wined3d is a PE dll, so the host is checked at run
time. Measured 2026-11-24 with the frame probe below: 0 swaps before, full title-screen frames after,
windowed and fullscreen (fullscreen is scaled to the window by GE's fullscreen hack, so it resizes).

### Frame probe (Wine commit `3a0a6edf`)

An embedded window shows through CALayerHost, so openSU never holds a game's pixels. With
`WINEMAC_FRAME_DUMP=<folder>` winemac reads back the frame at each GL swap (every
`WINEMAC_FRAME_DUMP_EVERY` swaps, default 60, and the first), saves it as
`<folder>/frame-<pid>-<swap>.ppm` (`frame-<pid>-latest.ppm` links the newest; `sips -s format png`
converts it) and prints a `winemac frame-dump:` line on stderr with the size, the share of non-black
pixels and the mean colour. No such line at all means the game never swaps. Embedded in openSU it
also saves the IOSurface handed to the layer openSU shows (`embed-<pid>-<swap>.ppm`, see 0010), and
`WINEMAC_EMBED_DEBUG=1` prints the hosted layer tree, with each layer's IOSurface contents, once
that layer is in it. The game's output goes to openSU's game log (`$TMPDIR/openSU/games/`).

`WINECOREAUDIO_DUMP=<folder>` does the same for sound (Wine `7750d032`, `90b099e` and later): each playback stream goes to
`sound-<pid>-<n>.wav` there, gaps included, and the Mac plays silence. `tests/sound_test.py --runner <dir>` uses it to check
waveOut, DirectSound, XAudio2 and WASAPI in 32 and 64 bits.

### GL games are black inside openSU (Wine commit `4939fcb5`)

openSU shows a Wine window through a CALayerHost of its layer tree. AppKit's GL backing layer
(`_NSOpenGLViewBackingLayer`) composites from a private surface that doesn't come through it, so a
GL game drew full frames while openSU showed black. While embedded, each swap copies the back buffer
on the GPU into one of two IOSurfaces, shown in a plain layer over the view, as the Metal path
already moves its layer. Measured 2026-11-24 with the probe: Zuma Deluxe's title screen in the
hosted layer, 640x480, 99.9% non-black.

Linux-only parts that build but do nothing here (not compiled or never enabled): winex11 and
winewayland drivers (configured `--without-x --without-wayland`), ALSA/PulseAudio/udev, esync,
fsync, ntsync, the Steam runtime, NVIDIA libraries.

Turned off at configure (`scripts/build-wine.sh`): `loader64` (Valve's extra `wine64` loader; the
x86_64 `wine` already is the 64-bit loader), `wineopenxr` (no OpenXR loader on macOS). `winedmo`
(Media Foundation and DirectShow decoding) is built against the LGPL FFmpeg from `build-deps.sh`.

## Status

- 2026-11-19: builds; a fresh prefix comes up as Windows 10, and 64-bit and 32-bit (WoW64) `cmd`
  run under Rosetta. First prefix takes about 30 s.
- 2026-11-19: Snakebird (Unity 4.6, D3D9, x86) through fumarole: signs in, Unity starts on wined3d,
  then Mono's heap (created right after `mono.dll` loads) turns invalid and the game hangs with no
  window. The same game on fedora with GE-Proton11-12 renders, so the fault is in the macOS build.
  Ruled out with `tests/`: threads and heaps, suspend/get/set context, suspended-start threads,
  write-watch, all in 32-bit and 64-bit; audio (fails the same with the audio driver off).
  (Correction, same day: wined3d does get a core context, `4.1 Metal`, GLSL 4.10, checked with
  `tests/d3d9_device.c`. The `GL_INVALID_ENUM` lines are sticky errors from Apple's GL, and the
  failing GLSL 3.30 gamma shader belongs to GE's fullscreen hack in `opengl32`, which compiles it
  in a legacy context; it doesn't affect rendering.)
- 2026-11-19: fixed by Wine commit `560052ff` (see above). Snakebird reaches its title menu through
  `fumarole launch 357300 --wine dist/GE-Proton11-12-macos-x86_64/bin/wine`; the in-game
  steamclient signs on to Steam over TLS (Schannel on the bundled gnutls).

- 2026-11-19: DXMT in the runner. `tests/d3d11_device.c` gets feature level 11_0 on Metal ("Apple
  M2", vendor 106b) and presents 30 frames, 32-bit and 64-bit; on wined3d it was feature level 9_3.
  The D3D9 test still passes on wined3d, and Snakebird reached its menu 2 of 2 times (24 s, 15 s).
  Installed for openSU at `~/Library/Application Support/openSU/wine/runners/GE-Proton11-12-macos-x86_64`.

- 2026-11-19: Snakebird with audio on reaches its menu through fumarole 2 of 2 (29 s, 16 s) and, on a
  fresh prefix with plain `bin/wine` and no Steam (openSU's launch), after 20 s. It hung there before
  patch 0004.

- 2026-11-19: Vulkan in the runner: `tests/vulkan_info.c` creates a 1.3 instance and sees "Apple M2,
  Vulkan 1.3" through winevulkan and MoltenVK, 32-bit and 64-bit.

- 2026-11-20: games inside openSU's window (openSU `docs/plans/mac-wine-embed.md`, step a). A game
  window's picture shown in another process through a CALayerHost, checked by the hosted colours
  changing (`tests/embed/`):
  - OpenGL (Gravity Circuit, and a native stand-in drawing like winemac): live with the window's own
    layer context and the window transparent at the back (A), also when fully covered; nothing shown
    when the view's layer moves to a new context (B), even with the window still ordered in.
  - D3D11 on DXMT (`tests/d3d11_device.c` presenting for 12 s at 120 Hz): live with A; with B only
    when the Metal view gets a separate CAMetalLayer in the new context, then 120 of 120 frames shown,
    present-to-glass p50 31.5-31.8 ms against 31.5 ms in its own window. Metal reports A's frames as
    not shown (it counts the transparent window), so A has no timing.
  - Picked A: it works for every kind of window content (OpenGL, Metal, GDI-drawn launchers).

- 2026-11-20: step b, the socket (Wine commit `0fb5b155`, contract in the plan above), proven with
  `tests/embed/client.py` standing in for openSU:
  - `tests/embed_input.c`: the screen is openSU's 1280x720 from the program's first look; focus,
    keys (a, b with their chars), a click at (50,60) landing at (50,60), the wheel, and a screen
    change to 1600x900 arriving as WM_DISPLAYCHANGE, after which a click at (10,10) lands at (10,10).
  - Vampire Survivors (`fumarole launch 1794680 -- -force-d3d11`, Player.log "Direct3D 11.0 [level
    11.1]"): shown live in the host, a click through the socket gets past its warning screen, and
    after the screen change the game redraws at 1600x900. That needed two fixes outside the socket:
    `686b3b1c` (win32u kept the old size as an emulated mode and scaled everything) and `1b6a6d4b` keeping
    DXMT's view sized with its window (a DXMT game drew at its old size after any window resize).
  - Wine's explorer.exe also connects (it makes the first display query in a prefix), so a `hello`
    without windows is normal; a game is up once a `window` message arrives.
  - Gravity Circuit embedded through openSU sat at window level 21 (Wine raises fullscreen windows),
    above openSU and every app. Embedded windows are now held at level 0, let clicks through and
    never become key; measured at layer 0, alpha 0, hosted live, openSU still the front app.
    `WINEMAC_EMBED_TEST=hello-only` says hello and nothing else, for openSU's fallback.
- 2026-12-09: one cursor source per move (openSU issue 274, Wine `03e3fa1b`). openSU sends both
  `mouse` and `relative` (game-window points) for each move while a game hides its cursor; winemac
  applies `relative` only while the game captures the cursor (ClipCursor, or a hidden cursor it
  warps) and `mouse` otherwise, moves its cursor with the relative motion and keeps the fraction.
  `client.py --cursor` with `embed_input.c`: all 7 clicks land where expected (on -7, the 3 captured
  ones landed at the last absolute point instead).
- 2026-12-05: XNA videos. `winedmo` is built against an LGPL FFmpeg 8.0.1 (`build-deps.sh`), so
  Media Foundation decodes WMV, and the FNA fork plays a game's own `.wmv` through Media Foundation's
  Source Reader. Dust: An Elysian Tail through fumarole on this runner played its 15 s splash to the
  end (355 frames at 24 fps, stereo at 44.1 kHz), and frames dumped from the decoder showed each logo
  in its colours; the game then went on. Open: on the first run after the prefix is updated for a new
  runner, the decoded type's `MF_MT_FRAME_RATE` reads as nonsense (41334 and 45145 fps seen; 24 on
  later runs). Playback times frames by their timestamps, so the splash still played in 15.0 s; only
  the logged rate and `Video.FromUriEXT`'s frame rate are wrong.

## Prior art used

- CrossOver (CodeWeavers, LGPL): the lcall/lretq idea for Rosetta (hack 20760), via public reports
  (Gcenx/macOS_Wine_builds#172, WineHQ 60494). No CrossOver code is copied.
- Whisky (Isaac Marovitz, GPL-3.0): looked at as a reference only; nothing taken yet.

## Runner layout (for openSU and fumarole)

`dist/GE-Proton11-12-macos-x86_64/`, about 490 MB:

- `bin/wine`: wrapper that puts `../lib` on `DYLD_FALLBACK_LIBRARY_PATH` (Wine dlopens gnutls and
  freetype by name) and execs `bin/wine.real`, the x86_64 loader (runs under Rosetta 2).
- `bin/wineserver`, `bin/wineboot`, `bin/winecfg`, ...; `lib/wine/{i386,x86_64}-windows` (PE),
  `lib/wine/x86_64-unix` (Mach-O); `lib/*.dylib` (gnutls, nettle, gmp, freetype).
- Use: `WINEPREFIX=<prefix> <runner>/bin/wine <exe>`. New WoW64, so 32-bit games need nothing
  extra; set `WINEDLLOVERRIDES="mscoree,mshtml="` on a fresh prefix to skip the Mono/Gecko
  dialogs. Graphics: DirectDraw and D3D9/10/11 through DXMT on Metal (`ddraw`, `d3d9`, `d3d11`,
  `d3d10core`, `dxgi`, `winemetal`; the file `DXMT` names the build, and wined3d's versions are kept
  in `lib/wine/wined3d/`); D3D8 through DXMT's `d3d8.dll` on its d3d9 (from -9). Vulkan 1.3 through MoltenVK 1.4.2 (`lib/libMoltenVK.dylib`,
  license in `share/licenses/`) for games that use Vulkan directly. No DXVK (see Graphics plan).
- Drawing inside openSU's window: winemac connects to the Unix socket named by
  `OPENSU_EMBED_SOCKET` (runners up to -6 read `PAINTEDWALL_EMBED_SOCKET`).

### DXMT's logs

DXMT writes its lines to Wine's own debug output, so they land in the launcher's game log with no
variable set (openSU: `$TMPDIR/openSU/games/opensu-<pid>-game-<n>.log`).
`DXMT_LOG_LEVEL` is `trace`, `debug`, `info` (the default), `warn`, `error` or `none`.
At `trace`, D3D9 (and D3D8, which runs on it) logs once a second what the game called per present
and where the time went (`d3d9: N presents in ... ms` and the lines after it).
`DXMT_LOG_PATH=<folder>` adds `<exe>_d3d11.log` and `<exe>_dxgi.log` there, but DXMT never flushes
them (`src/util/log/log.cpp` at the pinned commit), so a game ended by Close game leaves them empty.
Read the game log instead.

Measured 2026-12-05 on The Big Catch: Tacklebox through openSU 0.6.0-751: the game log has
`info:  Using feature level D3D_FEATURE_LEVEL_11_1` with and without `DXMT_LOG_PATH`, both files
stayed at 0 bytes through Close game and quit, and `MTL_HUD_ENABLED=1 MTL_HUD_LOG_ENABLED=1` counted
frames 50 to 666 in 5.15 s (about 120 fps).

## Releases

- `GE-Proton11-12-macos-14`: the sound device takes 10 ms at a time and `wineserver` runs at a high priority
  (`docs/issues/0010-sound-gaps-on-a-busy-mac.md`): Wine `7b66d974`; DXMT as in -12, FNA as in -4. Built whole on GitHub
  Actions at geproton-mac `58ac527`, with the same file list as -13. No file names a home folder. Measured 2026-12-25 from
  the unpacked tarball: `tests/sound_test.py` 30 of 30, and 20 of 20 with 8 programs computing alongside,
  `tests/dxmt_tests.py` 16 of 16, `tests/arm64/smoke.sh` passes. Recording is untested.
  sha256 `8bb412bf6814d96c443d974004ed88061e7c68e0fcef5be7d697d3581559f058`.
- `GE-Proton11-12-macos-13`: the sound device paces programs in place of a timer, sound threads get priority, and a sound
  probe (`docs/issues/0009-xaudio2-gaps.md`): `winecoreaudio.so`, `avrt.dll` and the XAudio2 and XACT DLLs from Wine
  `0648745d`; the rest is -12's own files. No file names a home folder (1913 checked). Measured 2026-12-25 from the
  unpacked tarball: `tests/sound_test.py` 8 of 8, `tests/dxmt_tests.py` 16 of 16, `tests/arm64/smoke.sh` passes. Recording
  is untested. sha256 `fa6c9746389c0f8494fae243fabcf4b97577aaffb37c1dbb2f5ad1e22e01bf04`.
- `GE-Proton11-12-macos-12`: Direct3D 9 queries, and old shaders that use a keyword as a filter name
  (`docs/issues/0008-limbo-shader-and-queries.md`): DXMT `53774642`, built on a hosted Mac, and `wined3d.dll` from Wine
  `a8b906b7`; the rest is -11's own files. No file names a home folder (1913 checked). Measured 2026-12-24 from the unpacked
  tarball: `tests/dxmt_tests.py` 16 of 16, `tests/arm64/smoke.sh` passes, LIMBO plays its opening scene.
  sha256 `b5fdecf5d5b2826c64dbcbc48e247c99b5ca5de7feead43dc927ca96d5a28772`.
- `GE-Proton11-12-macos-11`: Direct3D 9 games that load on a second thread no longer crash
  (`docs/issues/0007-d3d9-two-threads-crash.md`): DXMT `7dcef473`, built on a hosted Mac; the rest is -10's own files. No
  file names a home folder (1913 checked). Measured 2026-12-24 from the unpacked tarball: `tests/dxmt_tests.py` 14 of 14.
  sha256 `725a3c6352e39f42eec7e82dbfd5d4fb9c9aaa95d2c065d2281585ad21a4e00e`.
- `GE-Proton11-12-macos-10`: d3d9 call trace and a direct `GetRenderTargetData` read-back: DXMT
  `fccf1d68`; Wine as in -8, FNA as in -4. Built on the build volume at geproton-mac `0359528`; no
  file names a home folder (1913 checked). Measured 2026-12-09 from the unpacked tarball:
  `d3d8_triangle.c` (i386, x86_64), `d3d9_triangle.c`, `d3d9_fixed_function.c`, `d3d9_shaders.c`
  (i386) and `d3d9_textures.c` pass; Zuma's Revenge loads in 49 s on its D3D9 renderer and runs its
  title at about 14 fps embedded (1600 presents in the 111 s after loading). The rest of its frame is
  outside d3d9 (`docs/issues/0003-zuma-d3d9-slow.md`).
  sha256 `5e5ca7f46b17976f7fb5c53136d44016ff5de2419449efc7a7c3b7c5a396ad93`.
- `GE-Proton11-12-macos-9`: Direct3D 8 on Metal (DXMT's `d3d8.dll` on its d3d9, from DXVK's d3d8)
  and SSE float math in 32-bit DXMT: DXMT `efa11cc1`; Wine as in -8, FNA as in -4. Built on the
  build volume at geproton-mac `6220a9d`; no file names a home folder (1913 checked). Measured
  2026-12-09 from the unpacked tarball: `d3d8_triangle.c` (i386, x86_64), `d3d9_triangle.c`,
  `d3d9_fixed_function.c` and `d3d9_shaders.c` (i386) pass, `d3d9_textures.c` 13 of 13; Zuma's
  Revenge passes its card test (`Test3D\Warning` ""), loads in 63 s on its D3D9 renderer and shows
  the hi-res widescreen title in 3D with `HiRes` still 1 (issue 273).
  sha256 `4dc4ba3415d7af986c68800698742115854d5b00c07a04ebe83e7c4c2c6279bc`.
- `GE-Proton11-12-macos-8`: embedded cursor from one source per move (openSU issue 274): Wine
  `03e3fa1b`; d3d9 and ddraw name `winemetal.dll` as the driver file: DXMT `4d2243bb`; FNA as in -4.
  Built on the build volume at geproton-mac `1db3ed4`; no file names a home folder (1911 checked).
  Measured 2026-12-09 from the unpacked tarball: `client.py --cursor` lands all 7 clicks where
  expected, `d3d9_triangle.c` (32-bit) finds the driver file, Zuma's Revenge shows its title
  embedded. Zuma's Hi-Res revert (issue 273) stays open: it needs D3D8 on DXMT.
  sha256 `850b211aa8e8552ceae1de23937314de8281ba8a93f9d62d853098c68de4b723`.
- `GE-Proton11-12-macos-7`: winemac reads `OPENSU_EMBED_SOCKET` (openSU's code name again; -2 to -6
  read `PAINTEDWALL_EMBED_SOCKET`): Wine `4e51660e`; DXMT and FNA as in -6. Built on the build volume
  at geproton-mac `3ca08bb`; no file names a home folder (1911 checked). Measured 2026-12-09 from the
  unpacked tarball through `tests/desktop_run.py`'s embed stand-in: winemac says hello on the new
  variable, `d3d9_textures.c` passes, Zuma's Revenge shows its title embedded.
  sha256 `9a8b1a6621608b36ec168f034dc9bd67fa2b7a22ba4c0de1b46cff5ef3e69073`.
- `GE-Proton11-12-macos-6`: d3d9 with volume textures, vertex textures (vs_3_0 `texldl`) and sRGB
  reads and writes, and the frame probe saving a program's last present: DXMT `7f90ca7c` built on
  this Mac; Wine and FNA as in -5. Built on the build volume at geproton-mac `31b29bc`; no file names
  a home folder (1911 checked). Measured 2026-12-09 from the unpacked tarball: `d3d9_textures.c`
  (13 checks), `d3d9_shaders.c` (20) and `d3d9_fixed_function.c` (24) pass; Zuma's Revenge shows
  its title screen and Snakebird its title menu.
  sha256 `9529855b39225bfc738bb4bbaab323d1ecbf7270ed4ef917da6f6c751c51f62e`.
- `GE-Proton11-12-macos-5`: DirectDraw and D3D9 on Metal through DXMT's own front ends (no
  dxwrapper, no OpenGL): Wine `2b2c463c` (full-screen games outside openSU open as a titled,
  resizable window of the game's size; embedded windows keep their position under the menu bar),
  DXMT `a8afc724` built on this Mac (d3d9 with SM1-3 shaders, ddraw, emulated 16-bit modes), FNA as
  in -4. Built on the build volume at geproton-mac `1061e3c`; no file names a home folder (1911
  checked). Measured 2026-12-09 from the unpacked tarball: `d3d9_shaders.c` (20 checks) and
  `d3d9_fixed_function.c` (24) pass; Zuma's Revenge shows its title in an 800x600 window on the
  plain desktop; Snakebird (Unity 4, d3d9) shows its title menu.
  sha256 `a18382c42c173fc45ee08d68b018c13b43dd3314eaaab8da6d1d8c2af88a4a35`.
- `GE-Proton11-12-macos-4`: Wine `c3d20419` with `winedmo` on an LGPL FFmpeg 8.0.1, so Media Foundation
  decodes WMV; DXMT 0df86108; FNA from the user's fork `6ad3ae5` (XNA's non-public
  `GraphicsAdapter.IsProfileSupported` overload, `.wmv` through Media Foundation) with `fna/fna-launch.exe`,
  which runs an XNA game on FNA without changing its files. Built on the build volume at geproton-mac
  `99a2751`. Measured 2026-12-05 on this Mac: Dust: An Elysian Tail through fumarole `ca73ace` from its
  unmodified Steam files played its splash to the end (357 frames in 15.0 s) and went on.
  sha256 `efb3853b07bf81c5b5780f4e43abd7552cc75b8a85dc794cdb41853c79033abe`.
- `GE-Proton11-12-macos-3`: Wine from `SomeoneIsWorking/wine` `c3d20419` (Cmd+Q quits; a window
  with a Metal view closes without hanging; wineboot survives a Mac with no hostname set), DXMT
  0df86108, and FNA in `fna/` (`scripts/add-fna.sh`). Built on the build volume at geproton-mac
  `66f6d11`. Measured 2026-12-05 on this Mac: The Big Catch: Tacklebox through openSU 6b679344
  launched and closed, both by openSU's close and by WM_CLOSE (every process gone within 3 s),
  on the build before the wineboot fix; Dust: An Elysian Tail through fumarole's FNA overlay on this
  build reached `FNA3D Driver: D3D11` and stops at its WMV splash (FNA plays only .ogv).
  sha256 `44010346d7596df50f45303246b59500545c5ce310e6bcba45aaac94dde2bffd`.
- `GE-Proton11-12-macos-2`: Wine from `SomeoneIsWorking/wine` `474d1f2f` (the `geproton-macos` branch
  with `PAINTEDWALL_EMBED_SOCKET`), DXMT 0df86108, licences and sources in `share/licenses/`
  (`SOURCES.md`). Built on the build volume: no file names this user or a home folder (the only
  `/Users/` paths are DXMT's CI build's, `/Users/runner/work/geproton-mac/`), libraries name each other
  with `@loader_path`. Measured 2026-12-05 from the unpacked tarball: `cmd /c ver` on a fresh prefix,
  and The Big Catch: Tacklebox through fumarole in openSU 0.6.0-911-g09aa26b8 with embedding on
  (`[embed] hello from The Big Catch Tacklebox.exe`, DXMT feature level 11_1, 4829 frames in 40.2 s).
- `GE-Proton11-12-macos-1`: the runner as installed on 2026-11-24, packed as it was; it reads the old
  `OPENSU_EMBED_SOCKET` and carries this build machine's paths.

Xcode 27's SDK (macOS 27) has functions macOS 26 lacks; a build against it imported them weakly and
`wine` crashed at start (`pipe2`, `strchrnul`). `build-wine.sh` turns `pipe2` off in configure, Wine
commit `474d1f2f` drops `strchrnul`, and `scripts/check-weak-imports.sh` fails a build that imports any
other such function.

## Tests

`tests/build-tests.sh` builds each `tests/*.c` as a 32-bit and a 64-bit .exe (clang-cl, xwin SDK).
Run one with `build/wine/wine tests/build/<name>32.exe`; each prints `ok:` or `FAIL:`.

## Graphics plan

DXMT is built on GitHub's Macs, since its shaders need the Metal compiler that only a full Xcode has.
`scripts/release-dxmt.sh start <commit>` builds a pushed commit of the fork into a draft release
`dxmt-<sha>`, `fetch <commit>` downloads it to `dist/dxmt-dl/` and checks its sums, and
`tests/dxmt_tests.py --dxmt <checkout> --runner <dir>` runs the fork's test programs on a runner that has it
(`scripts/add-dxmt.sh <runner> <dir>`), with results that compare by `diff`. `record <commit>` publishes the
release and writes it to `dxmt/BUILD` as the runner's DXMT. A Mac with Xcode can run the same build with
`scripts/build-dxmt.sh`. `scripts/add-dxmt.sh <runner>`
installs that build after checking it against `dxmt/BUILD` (`--remove` puts wined3d back);
`package-runner.sh` calls it.

DirectDraw, D3D9, D3D10 and D3D11 run on Metal through DXMT, from the user's fork
SomeoneIsWorking/dxmt (branch `d3d9`), which adds d3d9 and ddraw front ends. The design and milestones are in `docs/plans/0006-d3d9-metal.md`. Vulkan runs through MoltenVK.
DXVK doesn't run on MoltenVK: DXVK 3.1.1 turns the device down with "Device does not support
required feature 'geometryShader'" (measured 2026-11-19 with `tests/d3d9_device.c`), because Metal
has no geometry shaders and DXVK requires them for every API.

## Why Rosetta and not FEX (measured 2026-11-19)

FEX runs inside Wine as Windows arm64 DLLs (`libarm64ecfex.dll`, `libwow64fex.dll`), so it needs an
arm64 Wine, and all Windows arm64 code keeps the thread's TEB in register x18. macOS zeroes x18
whenever a thread is switched out: a native test that set x18 read back 0 after `usleep` and
`sched_yield`, and kept it only across a non-blocking `getpid`. So Wine's own arm64 PE code and
FEX lose their TEB at the first context switch. Wine handles 16 KB host pages already; x18 is the
blocker. Making it work means rebuilding every arm64 PE module (Wine's and FEX's) to find the TEB
some other way, which is a research project, not a build fix. The plan for that, with the
replacement register measured, is in [docs/arm64-x18.md](docs/arm64-x18.md).

## Licence

The scripts, tools, tests and docs here are MIT (`LICENSE`). Each runner archive carries the licences
and sources of what it is built from (Wine, DXMT, FNA and the rest) in `share/licenses/`.

Built with AI assistance (Claude and other LLMs).
