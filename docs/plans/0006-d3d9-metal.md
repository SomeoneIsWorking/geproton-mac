---
id: 6
title: "D3D9 (and DirectDraw) on Metal through DXMT"
status: done
created: 2026-12-08
updated: 2026-12-10
---

# D3D9 (and DirectDraw) on Metal through DXMT

Status: milestones 1-9 done (2026-12-09). Design below; milestones at the end.

The user, 2026-12-08 on the Mac, after Zuma's Revenge showed a white window on wined3d over OpenGL
(`docs/issues/0001-zuma-revenge-white-screen.md`), ruled out OpenGL, asked why the first attempt ran
through Vulkan rather than Metal, and then asked for Metal.

So D3D9 games draw on Metal directly through our DXMT fork (SomeoneIsWorking/dxmt), built from
source on this Mac (`scripts/build-dxmt.sh`), with no OpenGL and no Vulkan in the path. wined3d's Vulkan renderer over MoltenVK was
tried first and is dropped as the target.

# Games run in a resizable Mac window

The user, 2026-12-08 on the Mac: game windows should be windowed and resizable, so the Mac's own
full screen can be used on them; this matters less for games launched from openSU, but still holds.

- A game that asks for exclusive full screen or a mode change gets an ordinary window instead. It's
  resizable, and its picture scales to the window's size.
- The green button and macOS full screen (its own Space) work on it, and Cmd-Tab always leaves it.
- It never captures the display.
- The user refined this, 2026-12-08 on the Mac: when a game requests full screen, the runner may do
  what the green button does, but that is not required. So answering a game's full-screen
  request with macOS full screen (the green button's own path, a separate Space, no mode change, no
  display capture) is allowed but optional.
- The d3d9 Metal path presents into a resizable window from the start; DXMT's D3D10/11 games
  behave the same.

# DirectDraw in DXMT itself, no dxwrapper

The user, 2026-12-08 on the Mac, after Zuma's title showed through dxwrapper, asked for the
dxwrapper layer to go too if possible, so the game talks to DXMT directly.

So DirectDraw 1-7 and Direct3D 1-7 become a `ddraw` front end in the DXMT fork, beside its d3d9,
drawing through the same Metal core (renderer, command stream, fixed-function shaders) rather than
through d3d9's COM interfaces. dxwrapper stays in the runner only until DXMT's ddraw shows Zuma's
title, then it leaves the runner, the packaging and the licences.

How it fits in the fork:

- `src/d3d9` splits into a static `d3d9_core` (everything but the DLL entry points) and `d3d9.dll`
  (`d3d9_main.cpp`, its exports and log). `src/ddraw` builds `ddraw.dll` on the same `d3d9_core`.
- The DirectDraw object owns one core device (`MTLD3D9Device`), made with the first surface on a
  hidden window of its own. Display modes go through `D3D9Display` (`setMode`, `cover`,
  `restore`): the display always changes at 32 bits per pixel and the 8 or 16 asked for is what
  ddraw reports and what its surfaces hold.
- Every DirectDraw surface is a core surface, the primary and its flip chain included; a texture's
  mip chain is one core texture whose levels back the mip surfaces. `Flip` rotates the core
  surfaces along the chain. The primary is shown by copying it into a core swap chain made on the
  target window (the clipper's window when windowed, showing the part of the primary under its
  client area) on `Flip` or on a `Blt` to the primary. An 8-bit primary lives in system memory and
  turns into colours through its palette on the way. Locks, `Blt`/`BltFast` (GPU copies and
  stretches, colour and depth fills, a CPU path for colour keys and mirroring), `GetDC`, palettes
  and clippers are the ddraw front end's own.
- The Direct3D 7 device drives the core device directly: render and texture stage states,
  transforms, lights and material, FVF draws (`DrawPrimitive`, `DrawIndexedPrimitive`, vertex
  buffers), `Clear`, scenes. Direct3D 1-3 (execute buffers, viewports, material and light handles)
  come after, on the same device.
- Each versioned COM interface (`IDirectDraw` 1/2/4/7, `IDirectDrawSurface` 1/2/3/4/7, `IDirect3D`
  1/2/3/7, `IDirect3DDevice` 1/2/3/7, `IDirect3DTexture` 1/2) is a thin adapter over one object.

Order, each step proved by a test program with known pixels in `tests/ddraw/` of the fork, run
through `tests/desktop_run.py --exe`:

1. `ddraw.dll` builds; `DirectDrawCreate`/`Ex`, caps, display modes, cooperative level,
   enumeration, `GetDeviceIdentifier`.
2. Surfaces: primary with a back buffer and `Flip`, windowed primary with a clipper, offscreen plain
   surfaces, `Lock`/`Unlock`, `Blt` and `BltFast`, colour keys, `GetDC`, palettes.
3. Direct3D 7: device on a 3D surface, z-buffer, textures, states, FVF draws; PopCap's Test3D quads
   read back right.
4. Zuma's Test3D and title through DXMT's ddraw; dxwrapper leaves the runner.
5. Direct3D 1-3.

Steps 1 and 2 done 2026-12-08, SomeoneIsWorking/dxmt 8951904 built here with
`scripts/build-dxmt.sh`: `tests/ddraw/ddraw_surfaces.c` reports "driver dxmt" and passes its three
cases through `tests/desktop_run.py --exe`, with the probe frames showing the expected pictures. In
`windowed`, a Lock-filled surface is stretched and copied with `Blt`/`BltFast` and colour-filled,
and the window shows it red and blue through a clipped primary. In `flip16` (640x480x16), colour
fills and a source-colour-keyed `BltFast` go into the back buffer and get flipped. In `flip8`, four
palette bands are written through `Lock` and flipped. Not covered by a test yet: `GetDC` and
`EnumDisplayModes`.

# Design

## Layers

    game -> ddraw.dll (DirectDraw 1-7, Direct3D 7), d3d8.dll (from milestone 9) or d3d9.dll
            (all SomeoneIsWorking/dxmt, branch d3d9; ddraw on one `d3d9_core`, d3d8 on d3d9's COM
            interfaces)
         -> winemetal -> Metal

Both DLLs are built from the fork on this Mac, recorded by commit in `dxmt/BUILD`, and replace
Wine's builtin `ddraw.dll` and `d3d9.dll` in the runner the way DXMT already replaces `d3d11.dll`
(`add-dxmt.sh`; wined3d's copies stay in `lib/wine/wined3d/`). No OpenGL and no Vulkan in the path.

## DirectDraw off wined3d

Wine's `ddraw` is written on wined3d, whose only GPU back ends are OpenGL and Vulkan, so DirectDraw
can't stay on it. dxwrapper's Dd7to9 (DirectDraw on D3D9) carried it first; it was replaced by
DXMT's own ddraw front end on the d3d9 core (see "DirectDraw in DXMT itself").

Zuma's Revenge (DirectDraw 7 + Direct3D 7) is the first target. Its start-up 3D test (PopCap's
`Test3D`) draws two quads with FVF 0x1c4 (pre-transformed, diffuse, specular, one texture), alpha
blended SRCALPHA/INVSRCALPHA with culling off, then locks the surface and compares pixels.

## d3d9 front end (DXMT fork)

- Shaders are Metal source generated at run time and compiled with `newLibraryWithSource` (the
  system's Metal compiler, present on every Mac). The fixed-function pipeline is one generator keyed
  by the state that changes its code (vertex inputs, texture stage ops and args, alpha test, fog,
  lighting), with a pipeline cache keyed by that key, the render target formats and the blend state.
  SM1-3 shaders get a DXSO-to-MSL translator with the same cache; pixel shaders 1.x-2.0 come first
  (dxwrapper's palette and colour-key shaders), vertex shaders after.
- State is applied, not only stored: blend, alpha test (in the shader), culling, depth and stencil,
  scissor, viewport, samplers through DXMT's sampler objects.
- Resources: textures and surfaces in the common formats (8888, X888, 565, 1555, 4444, DXT1-5; P8
  converted on upload), `LockRect`, `GetDC`, offscreen plain surfaces, render targets, depth
  stencil; `StretchRect`, `UpdateSurface`, `UpdateTexture`, `ColorFill`, `GetRenderTargetData`,
  `GetFrontBufferData`, `Reset`. Volume textures are 3D images with box locks (`LockBox`, one CPU
  copy per level with a slice pitch) and take `UpdateTexture`; they are never render targets.
- sRGB: an image whose Metal format has an sRGB form (8-bit RGBA/BGRA, BC1-3) gets sRGB views.
  `D3DSAMP_SRGBTEXTURE` samples through the sampled view, `D3DRS_SRGBWRITEENABLE` draws and clears
  through the target's, so blending happens in linear space; `CheckDeviceFormat` answers the sRGB
  queries from the same mapping (`D3D9SrgbPixelFormat`).
- Present goes through DXMT's `Presenter`, which scales the back buffer into the window's drawable.
- Trace (`d3d9_trace`, dxmt 7d4dac5): every COM method runs through `D3D9Logged`, so a failed call
  is always logged. With `DXMT_LOG_LEVEL=trace`, about once a second, the log has the presents in
  that second and, per present: the app's calls per method (locks per flag set) with their time,
  timed steps inside d3d9 (read-backs, GPU waits by reason, image allocations, the app's time
  inside a lock), command buffers, GPU waits, drawable waits and the MB held in CPU copies.
- `GetRenderTargetData` reads the rectangle straight into the destination through one read-back
  buffer the command stream keeps (dxmt fccf1d6).

### SM1-3 shaders (milestone 5)

- `d3d9_shader_bytecode`: decodes a shader's tokens (vs_1_1-3_0, ps_1_1-3_0) into instructions with
  their registers, modifiers and swizzles, the `dcl` and `def` declarations, and the registers used.
  `CreateVertexShader`/`CreatePixelShader` refuse a stream it can't decode.
- `d3d9_shader_msl`: writes one Metal function for a decoded shader and a variant key. Temporaries,
  address and loop registers are locals; float, int and bool constants come from a per-draw buffer
  (vertex: 256 float4, pixel: 224; 16 int4 and 16 bools each), with `def` values compiled in.
  Vertex variant: where each input register reads from (stream, type, offset, by `dcl` usage and
  index against the vertex declaration), through the same fetch helpers as the fixed-function
  vertex shader. Pixel variant: each sampler's texture kind and sampler state, the alpha test, and
  which inputs the vertex stage writes (a missing one reads 0).
- Vertex and pixel stages link by name: position, `diffuse`/`specular` for colours 0 and 1, `tc<n>`
  for texture coordinates, `fog`, and `u<usage>_<index>` for other vs_3_0/ps_3_0 semantics. These
  are the fixed-function names, so a shader vertex stage pairs with the fixed-function pixel stage
  and the other way round. The vertex stage gets the fixed-function half-pixel correction on its
  position.
- The Metal prelude (vertex fetch, fog, pixel centre, comparisons) and the sampler declaration are
  shared modules (`d3d9_msl_prelude`, `d3d9_sampler_key`), used by both generators.
- The pipeline cache keys a pipeline on its vertex and fragment functions and the output key.
- Device state holds the bound shaders and their constants; state blocks capture them by type.
- Pixel shaders 1.x add the `t` registers, `tex`/`texcoord`/`texkill`, the `texbem`/`texm3x*`
  family and 1.4's `phase`; values are clamped to [-8, 8], the `PixelShader1xMaxValue` reported.
- Proof: `tests/d3d9/d3d9_shaders.c` in the fork assembles shaders at run time with
  `D3DAssemble` (d3dcompiler_47) and reads back known pixels for each instruction group.
- Vertex textures: `D3DVERTEXTEXTURESAMPLER0-3` (state slots 17-20) are in the vertex variant key and
  bound to the vertex stage (winemetal's `WMTRenderCommandSetVertexTexture`); a vertex function
  samples an explicit level (`texldl`'s w, else 0). Volumes are `texture3d` in both generators.
- A shader vertex stage feeds fixed-function stage i with its oTi: with a vertex shader D3D9 leaves
  `TEXCOORDINDEX` at its default, so the stage number is the coordinate.
- Proof: `tests/d3d9/d3d9_textures.c` in the fork (13 checks: volumes through ps_2_0, the
  fixed-function stage and `UpdateTexture`; `texldl` colour and an R32F displacement; sRGB read,
  write and both; the `TEXCOORDINDEX` case).

## Frame probe

`DXMT_FRAME_DUMP=<folder>` makes DXMT's `Presenter` save the presented image as
`<folder>/frame-<pid>-<n>.ppm` on the first present and every `DXMT_FRAME_DUMP_EVERY` (default 60),
with a `dxmt frame-dump:` line giving size, share of non-black pixels and mean colour. It lives in the
presenter so d3d9, d3d10 and d3d11 all have it. `tests/desktop_run.py` sets it.

A frame is written once its command buffer completes, checked at the next present; the swap chain
flushes the rest when it's destroyed (`Presenter::finishFrameDump`), since present chunks keep the
presenter alive past it. Fixed 2026-12-09 in SomeoneIsWorking/dxmt 7f90ca7: `d3d9_textures.c`'s three
presents are saved as three frames. A run ended by killing the process still loses frames in flight.

## Windows

- Display modes are emulated, never switched: win32u's `EmulateModeset` (on by default in this
  Wine) records a game's mode and reports it back, and hands the driver its windows in the real
  monitor's coordinates. A full-screen window in an emulated mode reaches winemac as the whole
  monitor (its visible rect), with the game's picture letterboxed inside it (its window rect).
- A full-screen window is shown as an ordinary titled, resizable window of the size the game sees,
  with `NSWindowCollectionBehaviorFullScreenPrimary`, so the green button and macOS full screen work
  and Cmd-Tab leaves it. Answering a full-screen request with `toggleFullScreen` is allowed, not
  required.
- The picture scales to the window.
- Test runs keep the windows behind the user's and unfocused (`tests/desktop_run.py`).

Cause of the user's black screen (2026-12-08, the whole screen went black and could not be switched
away from): a full-screen game window covers the real monitor (above), and winemac showed it as a
borderless window over the whole screen at `NSStatusWindowLevel + 1` while the game was active
(`cocoa_window.m:minimumLevelForActive`), above the menu bar and the Dock.

How it's built in winemac (Wine fork):

- `window.c:present_window` decides: a window is presented when it isn't embedded, win32u flags it
  full screen (`WINE_SWP_FULLSCREEN`), it's visible and not minimised, has no title bar and no
  owner. It sends Cocoa the size the game sees (`NtUserGetWindowRect`) and the picture's rect (the
  window rect, in real coordinates).
- A presented `WineWindow` gets a title bar, close, minimise and resize, full-screen primary
  behaviour and an aspect ratio locked to the game's size. Its frame is that size, scaled down to fit
  the main screen's visible area, centred. Wine's rect for it never changes from the Mac side: its
  moves and resizes aren't sent back. The letterbox mask is dropped.
- Its content view's bounds are the picture's rect, so every subview (DXMT's Metal view, GL views)
  and the window surface scale with the window.
- Mouse positions, cursor warps and clip rects pass through the presented window's mapping (Mac
  content rect <-> picture rect), in `WineApplicationController`'s `winePointForMacPoint:window:`
  and `macPointForWinePoint:`. A window that isn't presented maps 1:1 as before.
- `WINEMAC_BACKGROUND=1` (`macdrv_hold_background`) holds a plain-desktop run behind the user's
  windows as the embed does: normal level, clicks pass through, never key or main, no activation,
  no cursor warp, clip or hide. `tests/desktop_run.py --plain` runs that way, without the virtual
  desktop and the embed socket, with Wine's `present` channel on. It logs each full-screen window's
  game, Wine and shown rects, and where DXMT's client view shows in its window.

## Milestones (each proved with a frame from the probe or a test program's known pixels)

The user, 2026-12-08 on the Mac, after this session was stopped by accident, asked to resume where
it stopped: shaders (milestone 4), the menu-bar offset (milestone 5), then the runner release, with
test runs kept windowed in the virtual desktop. In this list those are milestones 5, 6 and 7, after
DXMT's own ddraw (4), which was in progress.

1. Probe in the presenter. Done: SomeoneIsWorking/dxmt 05047f42; Tacklebox (D3D11) frame 240 shows
   its publisher splash through `tests/desktop_run.py`.
2. d3d9: textures, fixed-function pipeline, blend and other states, locks and copies; a test
   program per feature with known pixels. Done: SomeoneIsWorking/dxmt 76a1f937;
   `tests/d3d9/d3d9_fixed_function.c` (in the fork) passes all 23 checks through
   `tests/desktop_run.py --exe` (textures, blending, viewport, depth, ColorFill and StretchRect,
   UpdateTexture, triangle fans, state blocks, a directional light, alpha test, a lock between draws,
   DXT1, L8, texture factor, scissored Clear), and the probe frame shows the grid. Shaders still
   accept only null.
3. dxwrapper fork builds `ddraw.dll` in CI; Zuma's Revenge passes its 3D test (`Test3D`
   `FailureReason` empty) and its title screen shows in a probe frame. Done 2026-12-08:
   SomeoneIsWorking/dxwrapper 6f13cad (release `dxwrapper-6f13cad`) with dxmt 741bd4b; through
   `tests/desktop_run.py 3620` Test3D records an empty `FailureReason` and no warning, and present
   1260 shows the title screen ("Click to continue"). Upstream's Dd7to9 only chains onto a real
   ddraw's procs, so as the runner's own `ddraw.dll` its exports stayed null and the game jumped to
   0; the fork sets them directly, as upstream does for dinputto8. Zuma creates a pixel shader
   (`stub CreatePixelShader`) and draws its title without it. The top 33 rows of its 800x600 back
   buffer are black, the size of winemac's menu-bar offset (milestone 5).
4. DXMT's own `ddraw.dll` (see "DirectDraw in DXMT itself"): Zuma's Test3D and title screen in a
   probe frame with no dxwrapper in the runner; then dxwrapper is removed. Done 2026-12-08: through
   `tests/desktop_run.py 3620` with dxmt 70c3873 and Wine b5b0967, present 900 shows the title
   screen ("Click to continue") at full 800x600; dxwrapper, its workflow and DXMT's CI build left
   the repo, and the runner's DXMT is the local build recorded in `dxmt/BUILD`. The game drew it on
   its software DirectDraw path (Blt and Flip, no Direct3D device); its 3D path is still to be seen.
   DirectDraw surfaces done (steps 1-2 above). Direct3D 7 done (SomeoneIsWorking/dxmt 168b45a, `tests/ddraw/ddraw_d3d7.c`).
   Every failed ddraw call is logged, and every call with `DXMT_LOG_LEVEL=trace` (dxmt b7bfcd8).
   d3d9 takes 16-bit full-screen modes, emulated on the 32-bit display, as Windows does
   (dxmt 70c3873, `tests/d3d9/d3d9_fullscreen.c 16`): Zuma's 3D path asks
   `CheckDeviceType(R5G6B5, R5G6B5, full screen)`. A refusal sticks: the game stores
   `RuntimeError` under `HKCU\Software\SteamPopCap\ZumasRevenge\Test3D` and stays on its
   software DirectDraw path until it's removed. 2026-12-08: with the winemac fix in milestone 6,
   Zuma's loading screen fills the 800x600 probe frame through DXMT's ddraw, on that software path.
   Seen in `ddraw_d3d7.c`'s frame: a 1-pixel wrapped seam at a texel-aligned edge of a transformed
   quad, from the d3d9 core's pixel-centre placement; to check when Zuma's 3D path draws.
5. Pixel shaders 1.x-2.0, then vertex shaders. Done 2026-12-08: SomeoneIsWorking/dxmt a8afc72
   (recorded in `dxmt/BUILD`) reports shader model 3.0; `tests/d3d9/d3d9_shaders.c` passes its 20
   checks through `tests/desktop_run.py --exe` (vs/ps 1.1, 2.0, 3.0 and ps 1.4, shader and
   fixed-function stages mixed both ways, relative constants, texkill, alpha test, vertex fog, static
   if, sincos, m4x4, cmp, vPos), and `d3d9_fixed_function.c` still passes its 24. Snakebird
   (Unity 4.6, d3d9) shows its title menu in probe frame 1500 through `tests/desktop_run.py 357300`.
6. Window behaviour above. Seen 2026-12-08 with `tests/d3d9/d3d9_fullscreen.c` in the virtual
   desktop: d3d9 places its full-screen popup at (0,0) and winemac puts it at (0,33), below the
   macOS menu bar. Fixed for embedded windows (openSU and test runs) in Wine b5b0967: Cocoa
   no longer constrains their frame, so the popup stays at (0,0); the same 33 rows were missing
   from Zuma's frames through dxwrapper. Windows on the plain desktop done 2026-12-09 (Wine fork,
   see "How it's built in winemac"): through `tests/desktop_run.py --plain`, `d3d9_fullscreen.c`
   passes, and its 800x600 window is shown at (335,153)-(1135,753) on the 1470x956 desktop with
   DXMT's view filling it (0,0)-(800,600). Zuma's Revenge (`tests/desktop_run.py 3620 --plain`) is
   presented scaled to fit at the real screen's size, then at 800x600 once it sets its mode. Probe
   frame 900 shows its title. Not exercised: mouse mapping, a user resize and the green button
   (test runs take no input).
7. Runner release with DXMT's d3d9 and ddraw. Done 2026-12-09: `GE-Proton11-12-macos-5` (see the
   README's Releases).
8. The rest of d3d9, then the next runner release. The user, 2026-12-09 on the Mac (through the Mac
   coordinator), asked to resume the runner work if it still needs any. In order: vertex textures, volume
   textures and sRGB, each with a test in `tests/d3d9` and a game from the fumarole library that
   uses it where one exists; the shader vertex stage feeding fixed-function stages with a different
   `TEXCOORDINDEX`; then a release.
   The user's own hand test, not a test run's: clicking, resizing by hand and the green button on a
   presented game window (milestone 6).
   Done 2026-12-09 for d3d9: SomeoneIsWorking/dxmt e555ef8 adds volume
   textures, vertex textures and sRGB reads and writes. Through `tests/desktop_run.py --exe` with that
   build, `d3d9_textures.c` passes its 13 checks and its probe frame shows the grid;
   `d3d9_shaders.c` (20) and `d3d9_fixed_function.c` (24) still pass. No installed game uses the new
   features: Snakebird's Unity shaders have `texldl` only in its FXAA pixel shaders and no volume
   sampler, Zuma's Revenge draws through DirectDraw, Tacklebox is D3D11 and Dust runs on FNA. Both
   d3d9 games still draw on the new build: Snakebird's title menu in probe frame 1800, Zuma's title
   screen in frame 1140.
   Zuma's 3D path, 2026-12-09 (`tests/desktop_run.py 3620` with `WINEDEBUG=+loaddll` and
   `DXMT_LOG_LEVEL=trace`): its start-up test runs on DXMT, creating a Direct3D 7 device and drawing five
   scenes through DXMT's ddraw. `Test3D` then holds no `FailureReason` but `Warning` = "Unsupported video
   card: Apple M2", and the game draws on its software DirectDraw path (Lock, Blt, Flip). The card
   details come from Wine's own `d3d8.dll`, loaded and unloaded around the test: wined3d over OpenGL,
   reporting "Apple M2" as 1002:6810. Which field PopCap's check rejects isn't traced. D3D8 is the one
   graphics API in the runner still on wined3d and OpenGL. The 1-pixel seam above stays to be checked
   on a 3D path.
   Released 2026-12-09 as `GE-Proton11-12-macos-6` (see the README's Releases).
9. D3D8 off wined3d. The user, 2026-12-09 on the MacBook Air in openSU on -7 (openSU issue 273):
   Zuma's options say "Hi-Res mode is not recommended for your machine, and could cause problems...",
   and enabling it anyway didn't work: it reverted on its own. Cause (`docs/issues/0004-zuma-hi-res-not-recommended.md`):
   the game asks Wine's D3D8 (wined3d over OpenGL) for the card, whose driver file `aticfx32.dll`
   doesn't exist and whose "Apple M2" matches none of PopCap's names, so it runs in software and
   forces Hi-Res off. The fix: `src/d3d8` in the DXMT fork, ported from DXVK's d3d8 (zlib, copied
   with attribution) onto DXMT's d3d9 through a small bridge in d3d9 (`CopyRects`, the supported
   surface formats, and D3D8 behaviour: `Reset` gives `D3DERR_DEVICELOST`, point size minimum 0,
   vs_1_1 and ps_1_4 at most). `add-dxmt.sh` installs `d3d8.dll`. Done when a D3D8 test program's
   pixels are right, `adapter_probe`-style D3D8 identity names `winemetal.dll`, and Zuma's Revenge
   keeps Hi-Res and draws in 3D.
   Done 2026-12-09 for D3D8 itself: SomeoneIsWorking/dxmt 043854c (one rectangle copy in d3d9),
   c1ee8ff (the bridge: `IDxmtLegacyD3D*Bridge` with DXVK's IIDs, `CopyRects`,
   `IsSupportedSurfaceFormat`, DXMT's Config; point size minimum 0 and vs_1_1/ps_1_4 at most for
   D3D8) and fd9dcc0 (`src/d3d8` from DXVK 4e89ac38, `d3d8.dll` importing d3d9's
   `Direct3DCreate9`). DXVK's other D3D8 differences have nothing to act on in DXMT's d3d9: no
   lost-device state in `Reset`, no rejection of COPY with several back buffers, no SWVP constants in
   the caps, no losable state blocks, no vendor format hacks. `add-dxmt.sh` installs `d3d8.dll` on
   both arches and keeps wined3d's in `lib/wine/wined3d/`. `tests/d3d8/d3d8_triangle.c` (in the fork)
   passes on i386 and x86_64 through `desktop_run.py --exe`: the clear and triangle colours from the
   locked back buffer and through `CopyRects`, and adapter "Apple M2" with driver `winemetal.dll`,
   found in System32 and dated.
   Zuma's Revenge on that build, 2026-12-09 (`tests/desktop_run.py 3620`, 90 s, `WINEDEBUG=+loaddll`,
   `DXMT_LOG_LEVEL=trace`): DXMT's `d3d8.dll` loads with its `d3d9.dll` and unloads after the test, and
   `Test3D\Warning` is now empty (was "Unsupported video card: Apple M2"). The five Direct3D 7 test
   scenes run through DXMT's ddraw as before. Then the game doesn't go back to DirectDraw: it loads
   `d3d9.dll` again for its own D3D9 renderer (`Sexy::D3D9Interface` in `popcapgame1.exe`) and makes no
   further ddraw call. In the remaining ~75 s, d3d9 logs no warning or stub, and the frame probe saved
   only frame 1, 0% not black, so fewer than 60 presents. Before this build the software path showed
   the title screen. What the D3D9 renderer is waiting on isn't known: DXMT's d3d9 has no per-call
   trace (ddraw has one, b7bfcd8), so the next step is that trace, then one run. Until the D3D9 path
   draws, a runner with this `d3d8.dll` shows Zuma's Revenge black.
   Not black, slow: with `WINEDEBUG=+debugstr` the game logs "Resource Loading Time: 284902" (ms) on
   the D3D9 path against 33579 in software, and `sample` showed its busy thread almost entirely in
   Rosetta's runtime routines (x87 emulation). DXMT's 32-bit build used mingw's x87 default; with SSE
   float math (dxmt efa11cc) loading takes 88420 ms and the game reaches its title at 1280x720 in 3D
   (probe frame 2520: the widescreen hi-res title, animated), with `HiRes` 1 and `Test3D\Warning` "".
   The rest of the 88 s is taken to be the game decoding its hi-res art under Rosetta; not traced.
