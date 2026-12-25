# geproton-mac

A runner that plays Windows games on Apple silicon Macs without Rosetta: Wine built for arm64, with FEX, a dynamic
recompiler that translates the games' x86 code, and DXMT for Direct3D and DirectDraw on Metal. It runs 32-bit and 64-bit
programs, on its own or inside [openSU](https://github.com/SomeoneIsWorking/openSU), and needs macOS 26.4 or later.

What runs is in `docs/project-state.md`. How it works, and what was measured, is in `docs/plans/0007-arm64-fex.md`.

Up to 2026-12-25 this repository also built an x86_64 runner for Rosetta 2, from GE-Proton's Wine. That build has ended.
Its releases, `GE-Proton11-12-macos-1` to `-14`, stay up without updates, and its scripts and notes are in the history up to
`bba9058`.

## Releases

A release is a GitHub prerelease tagged `wine-arm64-<wine commit>-fex-<fex commit>`, and its notes say what is new and
what was checked. `wine-arm64.tar.gz` is the runner. `wine-arm64-sdk.tar.gz` holds the files DXMT is linked against.

## Build

`arm64.pin` names every source: Wine
([SomeoneIsWorking/wine](https://github.com/SomeoneIsWorking/wine/tree/geproton-macos-arm64), WineHQ's 12.0-rc3 plus a macOS
layer, with GE-Proton's `winedmo` for videos) and FEX
([SomeoneIsWorking/FEX](https://github.com/SomeoneIsWorking/FEX/tree/geproton-macos)). `dxmt/BUILD` names the DXMT build and
`fna.pin` the FNA sources. A change to one of them is a commit in its fork and a new pin here.

GitHub Actions builds a release: make a draft release, then `gh workflow run wine-arm64.yml -f release=<draft>` attaches the
runner and runs `tests/arm64/smoke.sh`. On a Mac, `scripts/build-wine-arm64.sh` does the same build, into `dist/wine-arm64`.
Each script takes `--help`. Sources go in `src/` and builds in `build/`, both gitignored. `BUILD_ROOT` moves them and `dist/`
elsewhere, and is outside any home folder for a release, so that no home path is compiled in.

DXMT is built on GitHub's Macs, since its shaders need the Metal compiler that only a full Xcode has.
`scripts/release-dxmt.sh start <commit>` builds a pushed commit of the fork into a draft release `dxmt-<sha>-arm64`,
`fetch <commit>` downloads and checks it, and `record <commit>` publishes it and writes it to `dxmt/BUILD`.
`scripts/add-dxmt.sh <runner> <dir>` puts a fetched build into a runner to try it.

## Runner layout (for openSU and fumarole)

- `bin/wine`: a wrapper that lets Wine find the libraries in `lib/`, from wherever the folder is put. `bin/wineserver` beside it.
- `lib/wine/aarch64-windows` (Windows DLLs for arm64 and x86-64 programs), `lib/wine/i386-windows`, `lib/wine/aarch64-unix`.
  `xtajit64.dll` and `xtajit.dll` are FEX.
- Use: `WINEPREFIX=<prefix> <runner>/bin/wine <exe>`. Set `WINEDLLOVERRIDES="mscoree=;mshtml="` when a prefix is made or
  updated, or Wine offers Mono and Gecko, and Microsoft's own `mscoree.dll` shows a message box.
- A prefix made by an x86_64 Wine is updated on first use, and an x86_64 Wine can't start in it afterwards
  (`docs/issues/0012-dotnet-and-old-prefixes-on-arm64.md`). fumarole keeps one for each kind.
- Graphics: DirectDraw and Direct3D 8 to 11 through DXMT on Metal (the file `DXMT` names the build). Vulkan 1.3 through
  MoltenVK 1.4.2. DXVK can't run on it, since it needs geometry shaders, which Metal lacks.
- Drawing inside openSU's window: winemac connects to the Unix socket named by `OPENSU_EMBED_SOCKET`.

XNA games run on FNA: `fna/fna-launch.exe` in the runner relinks a game's XNA assemblies in memory (`scripts/add-fna.sh`
describes the layout), in a prefix with .NET Framework 4.

### DXMT's logs

DXMT writes its lines to Wine's own debug output, so they land in the launcher's game log with no
variable set (openSU: `$TMPDIR/openSU/games/opensu-<pid>-game-<n>.log`).
`DXMT_LOG_LEVEL` is `trace`, `debug`, `info` (the default), `warn`, `error` or `none`.
At `trace`, D3D9 (and D3D8, which runs on it) logs once a second what the game called per present
and where the time went (`d3d9: N presents in ... ms` and the lines after it).
`DXMT_LOG_PATH=<folder>` adds `<exe>_d3d11.log` and `<exe>_dxgi.log` there, but DXMT never flushes
them (`src/util/log/log.cpp` at the pinned commit), so a game ended by Close game leaves them empty.
Read the game log instead.

### Frame and sound probes

An embedded window shows through CALayerHost, so openSU never holds a game's pixels. With
`WINEMAC_FRAME_DUMP=<folder>` winemac reads back the frame at each GL swap (every
`WINEMAC_FRAME_DUMP_EVERY` swaps, default 60, and the first), saves it as
`<folder>/frame-<pid>-<swap>.ppm` (`frame-<pid>-latest.ppm` links the newest; `sips -s format png`
converts it) and prints a `winemac frame-dump:` line on stderr with the size, the share of non-black
pixels and the mean colour. No such line at all means the game never swaps. Embedded in openSU it
also saves the IOSurface handed to the layer openSU shows (`embed-<pid>-<swap>.ppm`), and
`WINEMAC_EMBED_DEBUG=1` prints the hosted layer tree, with each layer's IOSurface contents, once
that layer is in it. The game's output goes to openSU's game log (`$TMPDIR/openSU/games/`).

`WINECOREAUDIO_DUMP=<folder>` does the same for sound: each playback stream goes to
`sound-<pid>-<n>.wav` there, gaps included, and the Mac plays silence. `tests/sound_test.py --runner <dir>` uses it to check
waveOut, DirectSound, XAudio2 and WASAPI in 32 and 64 bits.

## Tests

- `tests/arm64/smoke.sh <runner> <out>`: small programs for translation, threads, processes, videos and old prefixes.
- `tests/sound_test.py --runner <dir>`: waveOut, DirectSound, XAudio2 and WASAPI, in silence.
- `tests/dxmt_tests.py --dxmt <checkout> --runner <dir>`: the DXMT fork's own programs, with results that compare by `diff`.
- `tests/desktop_run.py`: a game or program behind the desktop's windows, its frames and sound kept in files.
- `tests/build-tests.sh` builds each `tests/*.c` for 32 and 64 bits. Run one with `tests/run.sh <runner> <exe>`.

## Licence

The scripts, tools, tests and docs here are MIT (`LICENSE`). Each runner archive carries the licences
and sources of what it is built from (Wine, FEX, DXMT, FNA and the rest) in `share/licenses/`.

Built with AI assistance (Claude and other LLMs).
