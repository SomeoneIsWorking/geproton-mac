# geproton-mac

GE-Proton's Wine built for macOS on Apple Silicon: an x86_64 Wine (new WoW64, so 32-bit games
run without 32-bit host code) running under Rosetta 2, with winemac.drv for windows and input.

Base: GE-Proton11-12 (proton-ge-custom tag), its `wine` submodule (ValveSoftware/wine
`fda79a58`) and `wine-staging`, patched by GE's own `patches/protonprep-valve-staging.sh`
section 2, unchanged, then the macOS layer in `patches/macos/`.

## Build

    scripts/prep-wine.sh     # GE patch set + macOS layer onto src/proton-ge/wine
    scripts/build-deps.sh    # x86_64 gmp, nettle, gnutls, freetype into build/deps
    scripts/build-wine.sh    # configure (first run) and make into build/wine

Each takes `--help`. Sources go in `src/` and builds in `build/`, both gitignored.

Source checkout (shallow, about 0.9 GB):

    git clone --depth 1 --branch GE-Proton11-12 https://github.com/GloriousEggroll/proton-ge-custom src/proton-ge
    cd src/proton-ge && git submodule update --init --depth 1 wine wine-staging
    git -C wine fetch --depth 2 origin e813ca5771658b00875924ab88d525322e50d39f   # GE's script reverts it

Needs from Homebrew: `llvm` and `lld` (PE compiler and `llvm-dlltool`; no MinGW), `bison`,
`flex`, `gpatch`. BSD `patch` mis-applies GE's patches (the Wayland series breaks with
`Oops.rej`), so the prep script puts GNU patch first on PATH.

## What doesn't build on macOS, and what was done

All of GE-Proton11-12's Wine patches apply. These spots fail to compile on macOS and are guarded
in `patches/macos/0001-build-guard-Linux-only-code-for-macOS.patch`:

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

Linux-only parts that build but do nothing here (not compiled or never enabled): winex11 and
winewayland drivers (configured `--without-x --without-wayland`), ALSA/PulseAudio/udev, esync,
fsync, ntsync, the Steam runtime, NVIDIA libraries.

Turned off at configure (`scripts/build-wine.sh`): `loader64` (Valve's extra `wine64` loader; the
x86_64 `wine` already is the 64-bit loader), `winedmo` (GE's ffmpeg video path; needs an x86_64
ffmpeg), `wineopenxr` (no OpenXR loader on macOS).

## Status

- 2026-11-19: builds; a fresh prefix comes up as Windows 10, and 64-bit and 32-bit (WoW64) `cmd`
  run under Rosetta. First prefix takes about 30 s.
- 2026-11-19: Snakebird (Unity 4.6, D3D9, x86) through fumarole: signs in, Unity starts on wined3d,
  then Mono's heap (created right after `mono.dll` loads) turns invalid and the game hangs with no
  window. The same game on fedora with GE-Proton11-12 renders, so the fault is in the macOS build.
  Ruled out with `tests/`: threads and heaps, suspend/get/set context, suspended-start threads,
  write-watch, all in 32-bit and 64-bit; audio (fails the same with the audio driver off).
  wined3d also gets a legacy GL 2.1 context, so GE's GLSL 3.30 gamma shader fails (separate issue).

## Tests

`tests/build-tests.sh` builds each `tests/*.c` as a 32-bit and a 64-bit .exe (clang-cl, xwin SDK).
Run one with `build/wine/wine tests/build/<name>32.exe`; each prints `ok:` or `FAIL:`.

## Graphics plan

D3D10/11 through DXMT (3Shain/dxmt, Metal); DXVK over MoltenVK where that works; wined3d over
OpenGL as the fallback, and first for D3D9.

## Why Rosetta and not FEX (measured 2026-11-19)

FEX runs inside Wine as Windows arm64 DLLs (`libarm64ecfex.dll`, `libwow64fex.dll`), so it needs an
arm64 Wine, and all Windows arm64 code keeps the thread's TEB in register x18. macOS zeroes x18
whenever a thread is switched out: a native test that set x18 read back 0 after `usleep` and
`sched_yield`, and kept it only across a non-blocking `getpid`. So Wine's own arm64 PE code and
FEX lose their TEB at the first context switch. Wine handles 16 KB host pages already; x18 is the
blocker. Making it work means rebuilding every arm64 PE module (Wine's and FEX's) to find the TEB
some other way, which is a research project, not a build fix.
