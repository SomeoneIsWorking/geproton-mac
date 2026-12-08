# Zuma's Revenge shows a white window

Status: open. Painted Wall's record of the same problem: `docs/issues/zuma-revenge-white-screen-mac.md`.

The user, 2026-12-08 on the Mac, reported that Zuma's Revenge shows only a white screen on the Mac, and asked for a fix that does not use OpenGL.

## Observed

Zuma's Revenge (Steam 3620) through fumarole on GE-Proton11-12-macos-4 shows only a white window.
It draws through DirectDraw 7, not D3D9 (`ddraw_surface1_Flip Ignoring flags 0x9` in the log), on
wined3d, which runs over OpenGL by default.

## Traced so far

- With `WINE_D3D_CONFIG=renderer=vulkan`, wined3d runs on MoltenVK ("Using the Vulkan renderer",
  a VkDevice and a swapchain at the window's size), so OpenGL is out of the path.
- The game flips with `DDFLIP_WAIT | DDFLIP_NOVSYNC`, so `ddraw_surface_update_frontbuffer`
  (ddraw/surface.c) blits each frame into the swapchain's front buffer with no present. The front
  buffer's draw binding is `WINED3D_LOCATION_DRAWABLE` (`wined3d_resource_update_draw_binding`),
  which the Vulkan renderer doesn't implement: each frame logs
  `wined3d_texture_vk_prepare_location Unhandled location WINED3D_LOCATION_DRAWABLE` and nothing
  reaches the screen.

## Test runs

The user, 2026-12-08 on the Mac, reported that running the game turned the whole screen black and left
no way to switch away from it. A test run of the game on 2026-12-08 took the whole screen. Test runs now go through the
windowed harness (see `CLAUDE.md`).
