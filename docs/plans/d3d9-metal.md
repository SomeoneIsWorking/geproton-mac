# D3D9 (and DirectDraw) on Metal through DXMT

Status: planned. Design below is filled in before the build.

The user, 2026-12-08 on the Mac, after Zuma's Revenge showed a white window on wined3d over OpenGL
(`docs/issues/zuma-revenge-white-screen.md`), ruled out OpenGL, asked why the first attempt
ran through Vulkan rather than Metal, and then asked for Metal.

So D3D9 games draw on Metal directly through our DXMT fork (SomeoneIsWorking/dxmt), built from
source in CI, with no OpenGL and no Vulkan in the path. wined3d's Vulkan renderer over MoltenVK was
tried first and is dropped as the target.

# Games run in a resizable Mac window

The user, 2026-12-08 on the Mac: game windows should be windowed and resizable, so the Mac's own
full screen can be used on them; this matters less for games launched from
Painted Wall, but still holds.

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
