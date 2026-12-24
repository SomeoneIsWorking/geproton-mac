# Native arm64 runner with FEX: x87 translated to the host's floating point

Status: resumed by the user, 2026-12-24 on the Mac (`0008-mac-work-resumed.md`), after being parked on 2026-12-09. The first question is answered below; nothing built yet.

## The user's requests

The user, 2026-12-09 on the Mac:

- After Zuma's Revenge's D3D9 path was blamed on the game's own x87 code under Rosetta 2 (a claim
  withdrawn 2026-12-10 after the user rejected it)
  (`docs/issues/zuma-d3d9-slow.md`): x87 should be translated to the host CPU's floating point, not
  emulated, whatever precision is lost.
- On FEX's 16 KB page problem: FEX can be modified to handle it.
- On the other macOS blockers below: they are acceptable, and running on arm64 is preferred since
  the aim is to drop Rosetta; none of this work may be specific to Zuma.
- Another route is the user's own x86port (`SomeoneIsWorking/x86port`).
- On x86port being 32-bit only: that can be changed.
- On 64-bit code running as ARM64EC: consider making it not run as ARM64EC.
- No Apple developer membership will be taken (2026-12-09): the restricted entitlement
  `com.apple.developer.cross-architecture-support` is out, and with it macOS's 4 KB page mode, the
  x18 API's entitlement-gated parts and per-thread hardware TSO. The runner works on 16 KB pages,
  keeps x18 through the fork's own TEB handling, and orders memory without hardware TSO.
- Wine could be dropped as well, since xmen2 and bl2 already run without it on their own native
  layers; build one generic native layer instead (2026-12-09): a title-neutral native Win32 layer over x86port in place of Wine, generalising
  what those ports' own layers do.

## Can it run without the entitlement? (2026-12-24)

**64-bit programs: yes. 32-bit programs: not in the way every project does it.** Nothing here needs a
developer account, SIP off or a security setting.

Measured on the M2, macOS 26.7.3, with `tests/arm64/host_limits.c` (`build-host.sh` builds and runs it),
a native program signed ad hoc:

| Needed by | What | Result |
|---|---|---|
| both | x18 kept for Windows' thread block | works: 16 threads x 2000 checks, none lost, with `com.apple.security.custom-x18-abi-toggle`, an entitlement any ad hoc signature may carry. Without it the process is aborted. A child made by `fork` alone loses the mode until it execs |
| both | running generated code | works, with `MAP_JIT` and by flipping a page from writable to executable |
| both | 4 KB pages | refused (`posix_spawn`: malformed Mach-O), so pages are 16 KB |
| both | x86 memory order in hardware | refused (`thread_set_x86_64_compat`: failure), so the emulator orders memory in software |
| 32-bit | memory below 4 GB | refused at every address tried |
| 32-bit | an aligned 4 GB window higher up | works |

So `os_set_custom_x18_abi_enabled()` replaces the TEB-in-a-pthread-key commit `cde5070f` even without
the restricted entitlement: x18 is the TEB, as Windows code expects, and no compiler change is needed.
The line below that says 32-bit code can't run without the entitlement holds for a 32-bit address used
directly as a host address.

### 64-bit route

Native arm64 Wine with FEX's ARM64EC DLL on 16 KB pages. Wine's shared data page moves above 4 GB
(`WINE_HIGH_USER_SHARED_DATA` in Hadron, `WINE_USER_SHARED_DATA` here). Hadron ships this as its
`--dev` build, "64-bit programs only", and Irz-Z/wine-macos-native ran an x86-64 program with audio on
macOS 26.6.2 (both read, not run here). The costs:

- Memory order in software. A tight loop of three loads and a store took 0.33-0.44 ns plain and
  0.91-1.16 ns ordered, 2.5 to 3.2 times as long. That is the worst case, with everything in the
  nearest cache; a game's figure needs a game. Rosetta uses the hardware mode, so an unentitled
  runner may well be slower than Rosetta on 64-bit games. This decides whether the route is worth
  shipping, so it is measured first.
- 16 KB pages: guard pages and partly freed pages that share a host page misbehave (Hadron's Wine
  patches 0028-0030 and FEX patches 0002-0003 cover the cases it met).
- A 64-bit program with a fixed low base address, or one that reads 0x7ffe0000 directly, fails.

### 32-bit routes

1. **Rosetta, as now.** The current runner keeps 32-bit games. No work. Rosetta is whole through macOS
   27, and Apple keeps a subset for older games after it.
2. **A 4 GB window.** The program's address A lives at window + A. The emulator adds the window's base
   to every access (arm64 does it within the load or store for most of them), and Wine converts
   every pointer that crosses between 32-bit and 64-bit code. In the `geproton-macos` branch that is 745
   thunks in `wow64` and `wow64win` with about 1300 conversions, plus 23 files on the Unix side
   (counted with grep), and DXMT's own thunks. Memory order in software comes on top. Weeks of work,
   and a fork that conflicts with every Wine update. Only Irz-Z describes this
   (`docs/32bit-design.md`), with nothing built as of 2026-10-17.
3. **Another project's signed loader.** Hadron's release holds a Wine loader Apple has approved, and its
   `CONTRIBUTING.md` documents running libraries built by others under it ("the signed loader accepts
   libraries it was not signed with"). It would give 32-bit, 4 KB pages and hardware memory order
   without an account. It has only been run on macOS 27, this Mac has 26.7.3, and the runner would
   depend on a stranger's certificate, which its owner or Apple can withdraw. The user's call; nothing
   of it was downloaded.
4. **A free Apple account.** Wine's wiki still says paid only, and that work to allow free accounts is
   under way (read 2026-12-24).

Recommendation: 64-bit goes native, 32-bit stays on Rosetta, and route 2 waits until Rosetta's end is
near or route 4 has failed to arrive.

### What changed upstream since 2026-12-09

- Wine 12.0-rc3 (2026-12-18) carries the arm64 macOS support; its loader still needs the restricted
  entitlement as built, so an unentitled build needs the high shared data page.
- FEX merged macOS fixes to its Windows side (`CTR_EL0` from the registry, cache line size); upstream
  accepts no AI-written code, so changes stay in the user's fork.
- iagodpassos/wine-macos-arm64 packages upstream Wine with Mach9's patches, signed, macOS 27 only.

### Order from here

1. A 64-bit console program under arm64 Wine 12.0-rc and FEX's ARM64EC DLL, unentitled, built in CI.
   Upstream Wine rather than GE's 11, since the arm64 work is already in it; GE's patches come after
   the route has proved its worth.
2. The same program's speed against the Rosetta runner, single and multithreaded. If software memory
   order loses badly, stop there and record it.
3. DXMT for arm64 (the CI build gains an arm64 LLVM and an ARM64X target), then a 64-bit D3D11 game.

## The problem

32-bit games built before SSE2 was the default do their float math on the x87 FPU
(`popcapgame1.exe`: about 58,800 x87 instructions, about 300 SSE). Rosetta 2 emulates x87 exactly
(80-bit), which is slow: an x87 multiply/add/sqrt/`fistp` loop ran 150x slower than the same loop in
SSE under this runner. Rosetta has no setting that trades precision for speed.

## The direction

The runner leaves Rosetta: Wine runs natively on arm64 macOS and x86 Windows code runs through FEX,
in the user's fork, with FEX's reduced-precision x87 mode (x87 operations as 64-bit doubles on the
host). DXMT stays the graphics path, built for arm64. Everything is general runner work: no game's
name, executable or behaviour appears in any code path; a game is only a test case.

FEX on macOS needs, from memory before the research (checked below, most are now solved by macOS
26.4+ and the cross-architecture entitlement):

- Wine running natively on arm64 macOS, with FEX loaded as its x86 emulator
  (`libwow64fex.dll` for 32-bit, `libarm64ecfex.dll` for 64-bit through ARM64EC).
- 4 KB guest pages on 16 KB host pages (the user's call: modify FEX for it).
- macOS reserving register x18, which Windows' arm64 ABI uses for the thread block.
- JIT memory through `MAP_JIT` and per-thread write protection.
- No public way to turn on Apple silicon's TSO memory ordering, so FEX emits barriers instead.

## What exists (research, 2026-12-09)

Read-only research: Wine's GitLab API, `gh api`, the local Xcode 27.2 SDK headers, and the local
DXMT checkout. Nothing was built or run. "Confirmed" means read in source, a header or a primary
post. "Inferred" means reasoned from those and not checked.

The short version: macOS 26.4 to 26.6 added kernel support for exactly this kind of runner. Upstream
Wine merged native arm64 macOS on 2026-11-26. Three open projects already run arm64 Wine + FEX +
DXMT on macOS, and their FEX and Wine changes are permissively licensed (FEX: MIT) or LGPL (Wine). Most of
the work is porting known changes onto the user's forks, not inventing them. The 16 KB page problem
doesn't need a FEX mod: macOS runs the process with 4 KB pages.

### 1. Native arm64 Wine on macOS

**Upstream Wine** (confirmed). Brendan Shanks' MR 12716, "Add support for ARM64 on macOS", merged
2026-11-26 and is in Wine 11.23 (tagged 2026-11-27) and 12.0-rc1
([MR](https://gitlab.winehq.org/wine/wine/-/merge_requests/12716),
[cover letter](https://list.winehq.org/hyperkitty/list/wine-gitlab@list.winehq.org/thread/XFL3OGU664BRVF7WJN6GJKCKMRQSWQA2/)).
Its commits, read through the GitLab API:

- `f858e69b` ntdll: custom x18 ABI mode, plus `0864ebec`, `853419aa`, `d6e8b8ee` (signal handlers
  and the syscall dispatcher stop using x18 on the macOS side).
- `a5c374e5` ntdll: `preloader_exec()` re-execs the loader with `posix_spawnattr_set_4k_page_size_np()`
  and `POSIX_SPAWN_SETEXEC`.
- `c76ef55e` loader: links with `-pagezero_size,0x200000000` (8 GB PAGEZERO), `-no_fixup_chains` and
  `-x86_64_layout_emulation` when the linker has it, then frees the PAGEZERO range for Wine's own use.
- `e973273c`, `3803d166`, `8f5129a0` makefiles: the loader becomes `wine.app`, signed with
  `loader/wine_arm64_entitlements.plist`, which holds one key,
  `com.apple.developer.cross-architecture-support`. Configure takes `CODESIGN_IDENTITY` and
  `PROVISIONING_PROFILE`, and warns that Wine "will crash on launch on an unmodified macOS system"
  without them.
- `4fd5fe15` documentation: macOS 27 is required. The APIs are in 26.5, but there the dyld shared
  cache sits where PAGEZERO needs to reach, so "particularly large, non-relocatable EXEs" may fail.

The entitlement is restricted. It needs a paid Apple Developer membership ($99/year), an App ID with
the "Cross-architecture Compatibility Framework" capability, an Apple Development certificate, and a
development provisioning profile naming the Mac. Free accounts don't work yet, and Apple is "actively
working" on that ([wiki](https://gitlab.winehq.org/wine/wine/-/wikis/MacOS-Building/ARM64-Provisioning-Profiles),
read through the wikis API). Shanks' earlier post says disabling SIP is the other route and doesn't
recommend it ([wine-devel, 2026-08-07](https://list.winehq.org/hyperkitty/list/wine-devel@list.winehq.org/thread/CKG5CEN2BE5VRXZ7O7NX4YUSBH3247WH/)).

What the entitlement unlocks, from that post and the projects below: 4 KB page mode, memory below
4 GB, and per-thread hardware TSO. That reverses this repo's 2026-11-20 finding that the low 4 GB is
closed to arm64 processes (`docs/arm64-x18.md`), which was measured without it.

**x18** (confirmed, `MacOSX.sdk/usr/include/os/arch/arm64.h`). `os_set_custom_x18_abi_enabled(bool)`
and `os_custom_x18_abi_enabled()`, macOS 26.4+. In custom mode x18 is an ordinary register for that
thread and survives context switches. The thread must switch out before calling any macOS code,
signal handlers included, and switching destroys x18's value. Calling it with the current state
aborts. Wine switches on when entering PE code (`call_user_mode_callback`, syscall return) and off in
the syscall and unix-call dispatchers and `init_handler()`. Upstream's way replaces the user's
TEB-in-a-pthread-key commit `cde5070f` on `SomeoneIsWorking/wine` `geproton-macos`: no clang change,
and x18 stays the TEB as Windows code expects. Whether this call itself needs the entitlement isn't
stated in the header (unknown). Irz-Z/wine-macos-native took the TPIDRRO route like `cde5070f`
([repo](https://github.com/Irz-Z/wine-macos-native)).

**16 KB pages in Wine** (confirmed). Wine lays out memory in 4 KB pages with 64 KB allocation
granularity. On a 16 KB host it can partly fake 4 KB protections, but Shanks says full 4 KB semantics
can't be emulated. Upstream avoids it entirely by running the whole process in 4 KB page mode.
Hadron's patches show what breaks without it: guard pages sharing a host page with committed memory
end up writable (its FEX patches 0002 and 0003 move FEX's guards to 64 KB), and partial-page decommit
needs care (its Wine patches 0028 and 0029). These matter only without the entitlement, and without
it 32-bit code can't run anyway.

**W^X**. Apple silicon refuses RWX mappings. Wine maps `PAGE_EXECUTE_READWRITE` writable and flips it
to executable on an execute fault and back on a write fault (confirmed from athei's FEX commit
`f7470bacd4` and Hadron's Wine patch 0007). For a JIT that costs two faults and two `mprotect()` per
write. Hadron measured about 40k flips and a 250 ms stall per `steamclient.dll` reload in Portal.
Hadron's Wine patch 0007 adds `MEM_EXTENDED_PARAMETER_WINE_UNIX_JIT` to `NtAllocateVirtualMemoryEx`,
backing such allocations with `MAP_JIT` while the caller toggles `pthread_jit_write_protect_np()`. Not
in upstream Wine (`include/winnt.h` on master has no such name, checked 2026-12-09).

**Who ships it**:

- CrossOver: a Preview with arm64 Wine and FEX for i386 and x86_64 (ARM64EC) emulation, released late
  July 2026 per Shanks' post. Its FEX source wasn't looked at here.
- [Hadron](https://github.com/Broyojo/hadron) (Broyojo): upstream Wine at `6a4bd25b`, FEX at
  `4f9c1f1e`, DXMT at `25ea28f8`, plus 54 Wine patches and 12 FEX patches in `patches/`. Origin of
  the FEX unixlib port, the W^X JIT buffers and per-thread TSO, which athei later took up.
- athei: [FEX `macos-patched`](https://github.com/athei/FEX/tree/macos-patched) (62 commits on
  FEX-Emu main, 27 behind on 2026-12-09), [DXMT `macos-patched`](https://github.com/athei/dxmt/tree/macos-patched)
  (64 ahead), [wine-build](https://github.com/athei/wine-build),
  [mtld3d](https://github.com/athei/mtld3d) (D3D9 straight to Metal), and
  [mach9](https://github.com/athei/mach9) (zlib), a signed arm64 Wine app with FEX's reduced x87
  precision on by default.
- [Protium](https://github.com/0xLeathery/protium) (GPL-3.0 for its own files): Proton 11's Wine as
  arm64 ([protium-wine `macos-arm64`](https://github.com/0xLeathery/protium-wine), a Proton 11 tree
  like the user's GE fork), built `WINE_ARCHS=arm64ec,aarch64,i386` with llvm-mingw 20261020. FEX,
  DXMT, Mesa and vkd3d-proton come from athei's branches. Needs macOS 27 and a paid developer
  account. 32-bit D3D9 games (Left 4 Dead, CoD: World at War) are listed as working.
- Smaller: [MetalSharp-Wine](https://github.com/metalsharp/MetalSharp-Wine) (AGPL, sets
  `TSOEnabled` off by default), [Zagrios/FEX](https://github.com/Zagrios/FEX) (a Darwin port of
  FEXCore for Linux guests, not Wine), [dbc-hbin/FEX-darwin](https://github.com/dbc-hbin/FEX-darwin),
  [hyperbridge](https://github.com/t0b1kent/hyperbridge).

### 2. FEX

**Host OS** (confirmed). FEX-Emu upstream supports Linux only for running Linux programs
(FEXInterpreter), with no macOS plans
([discussion 3267](https://github.com/FEX-Emu/FEX/discussions/3267)). Its Windows frontends are a
different case: `libwow64fex.dll` and `libarm64ecfex.dll` are arm64 PE DLLs built with llvm-mingw that
run inside Wine. Their only host-specific piece is a small Wine unixlib,
`Source/Windows/UnixLib/FEXUnixLib.cpp`, which uses Linux `prctl` (hardware TSO, unaligned atomics,
VMA names, TPIDRRO CPU index) and links `librt`. athei's `f7470bacd4` ("Windows: Support Wine on
macOS") stubs those out on macOS, adds the `MAP_JIT` path through Hadron's Wine parameter, keeps FEX's
own allocations above 8 GB (ARM64EC) or 4 GB (WoW64) so the guest's low memory stays free, and reads
`CTR_EL0` from the registry because macOS traps the read.

**Plugging into Wine** (confirmed, `dlls/wow64/syscall.c` on master). For a 32-bit process on an
arm64 host, `wow64.dll` loads the DLL named by the default value of
`HKLM\Software\Microsoft\Wow64\x86`, falling back to `xtajit.dll`. Pointing it at `libwow64fex.dll`
plugs FEX in. ARM64EC (64-bit x86) goes through `libarm64ecfex.dll` and needs Wine built with the
`arm64ec` architecture.

**Pages** (confirmed for upstream, inferred for the fix). FEX assumes 4 KB host pages, which is why
Asahi runs it in a muvm microVM with a 4 KB guest kernel: Asahi's kernel uses 16 KB pages, and
booting it with 4 KB needs hacks because the IOMMUs only take 16 KB pages
([Fedora FEX change](https://www.fedoraproject.org/wiki/Changes/FEX),
[muvm](https://github.com/AsahiLinux/muvm),
[Asahi broken software](https://asahilinux.org/docs/sw/broken-software/)). On macOS the process
runs in 4 KB page mode through Wine's `posix_spawnattr_set_4k_page_size_np()`, so FEX sees 4 KB pages
and **needs no 16 KB mod**. The user's proposed FEX modification is unnecessary while the
entitlement is available. Hadron's 64 KB guard patches cover the 16 KB case if it ever comes back.

**JIT memory** (confirmed). `pthread_jit_write_protect_np()`, `pthread_jit_write_protect_supported_np()`
and `pthread_jit_write_with_callback_np()` are in the SDK's `pthread.h`. athei's FEX toggles write
mode around every code-buffer write when the unixlib says it's supported, and otherwise uses RWX
through Wine's page flipping (slow but correct). Inferred: a `MAP_JIT` mapping needs no extra
entitlement outside the hardened runtime.

**TSO** (confirmed). FEX options in `FEXCore/Source/Interface/Config/Config.json.in`:

- `TSOEnabled` (default on) is the master switch. Off "highly likely" breaks multithreaded code.
- `VectorTSOEnabled` (default off) also makes vector loads and stores ordered.
- `MemcpySetTSOEnabled` (default off) also orders `REP MOVS` and `REP STOS`.
- `HalfBarrierTSOEnabled` (default on) backpatches unaligned accesses to half-barrier atomics.
- `StrictInProcessSplitLocks` (default off) takes a global lock for an atomic that splits a
  cacheline.

Software TSO turns ordinary loads and stores into acquire/release ones plus barriers. Its cost
wasn't measured here. With hardware TSO, FEX drops those (`CTX.SetHardwareTSOSupport`).

**x87** (confirmed). `X87ReducedPrecision`, bool, default off, "Emulates X87 floating point using
64-bit precision". It applies to every x87 instruction, not to one program. Set it with the
environment variable `FEX_X87REDUCEDPRECISION=1` (FEX's `EnvLoader` reads `FEX_<OPTION>`), or in
FEX's JSON config under `Config`, or per executable under `AppOverrides`. athei's branch fixes its
correctness: `88bffcf13d` keeps `FILD`/`FISTP m64` copies exact (Delphi's `System.Move`),
`53677279de` honours 24-bit precision control by emitting a float32 copy of each block, and
`8ac6678339` stores the integer indefinite value from `FIST`. Upstream lacks these.

### 3. TSO from userspace on macOS

Confirmed: `thread_set_x86_64_compat(uint32_t enable)` in `MacOSX.sdk/usr/include/mach/mach_traps.h`
switches the calling thread into Apple silicon's x86 memory ordering. It's per thread, new threads
don't inherit it, and it needs the cross-architecture entitlement (Shanks' post, Hadron's Wine patch
0006, athei's FEX `f9a55bff49`). Hadron verified it with a message-passing litmus test: hundreds of
reorderings per 5M rounds become none. `os_cross_arch_is_supported(OS_CROSS_ARCH_X86_64)` (macOS 26.6,
`os/arch/arm64.h`) says whether the kernel offers these features.

Two designs exist. Hadron's Wine patch 0006 switches every thread on before it first runs Windows code.
athei's FEX `f9a55bff49` switches a thread on where it enters JIT code and off before syscalls and unix
calls, because native code runs slower in TSO mode. It issues the trap with its own `svc` so a
suspended thread's PC stays inside a PE module. `FEX_HARDWARE_TSO=0` turns it off, and without the
trap FEX quietly keeps software TSO. Protium keeps TSO on for the whole game. Before 26.5 there was no
public way, and only Rosetta used the bit.

### 4. DXMT on arm64

Confirmed from `~/repo/dxmt` (the user's fork, upstream 3Shain/dxmt):

- `build-arm64ec.txt` is a meson cross file for `arm64ec-w64-mingw32-gcc/g++` with `-marm64x`,
  host `cpu_family = 'aarch64'`. It builds ARM64X DLLs (native arm64 plus ARM64EC in one file) for
  64-bit x86 programs through ARM64EC. Upstream added it in `7ef5d9c` (2026-03-09), added
  `-marm64x` in `3b78076`, and packages an ARM64EC build in CI since `856d9f3` (2026-08-04).
- `meson.build` installs `aarch64` PE DLLs to `aarch64-windows` and builds the unix side with
  `native_compiler_arch = 'arm64'`. `src/winemetal/meson.build` builds the unix library for
  `x86_64` or `aarch64`.
- The unix side (`winemetal.so`, Metal calls plus `airconv`) needs a native arm64 build of the same
  code and a static arm64 LLVM 15 (`native_llvm_path`, default `/usr/local/opt/llvm@15`). Protium
  builds that with `macos/build-llvm15.sh`.
- `-DDXMT_PAGE_SIZE=4096` is hard-coded, which holds in 4 KB page mode.
- A 32-bit game loads the `i386` DXMT DLLs. Under WoW64 on arm64 those are x86 code, so FEX emulates
  them too, and only `winemetal.so` is native. The user's fork already builds them with SSE, not x87.
- athei's DXMT `c3ec09874` (winemetal libmingwex order on ARM64EC) and Hadron's DXMT patch 0003
  (`__icall_helper_arm64ec`) are ARM64EC link fixes.

### 5. Graphics on arm64 Wine

Confirmed: winemac.drv runs as arm64 in upstream Wine 11.23, Hadron, Protium and mach9, and Protium
plays D3D9, D3D11 and Vulkan games through it. DXMT finds Wine's window through a `macdrv_functions`
table in CrossOver's layout. Upstream Wine doesn't export one, so Hadron's Wine patch 0003 adds it
and creates the client surface on demand. The user's `geproton-macos` branch already serves DXMT
under Rosetta, so it presumably has an equivalent (inferred, not checked).

## Path to the first milestone

The milestone is a 32-bit x86 test exe running under arm64 Wine with FEX's WoW64 side on this Mac,
printing a result. My recommendation follows. Sizes are rough, for one agent.

The steps below assume the entitlement; "Order from here" above replaces them. Before step 1, the user decides two things:

- **A paid Apple Developer membership** and a provisioning profile for this Mac. Without the
  entitlement there's no 4 KB mode, no low 4 GB and no hardware TSO, so 32-bit code can't run.
- **The llvm-mingw toolchain**, an official GitHub release, checksummed, under `~/dev/`. FEX's DLLs
  need it, and it was declined on 2026-11-20 (`docs/arm64-x18.md`).

Steps:

1. **Wine: port upstream's arm64 macOS support onto the fork** (`SomeoneIsWorking/wine`, a new branch
   `geproton-macos-arm64` off `geproton-macos`). Replace `cde5070f` (TEB in a pthread key, shared
   user data above 4 GB, 16 KB loader) with MR 12716's commits: custom x18 ABI, 4 KB spawn, 8 GB
   PAGEZERO, `wine.app` signing. Take any arm64 ntdll and wow64 prerequisites that landed between
   11.0 and 11.23. protium-wine `macos-arm64` is a Proton 11 tree that already did this, which makes
   it a guide for conflicts. **2 to 4 days.** The base is Wine 11.0, twelve dev releases behind.
2. **Build Wine `--enable-archs=aarch64,i386`, signed** (`scripts/build-wine.sh` and
   `prep-wine.sh` in this repo gain an arm64 mode). Leaving ARM64EC out of the milestone also avoids
   the lld EC link failure seen on 2026-11-20. Then `wineboot` a prefix and run an arm64 hello. **1
   day.** Signing is new to this repo.
3. **FEX: a fork with a branch** (`SomeoneIsWorking/FEX`, branch `geproton-mac/macos`, from athei's
   `macos-patched`, MIT). It carries the Darwin unixlib, `MAP_JIT` buffers, per-thread hardware TSO
   and the reduced-precision x87 fixes. Build `libwow64fex.dll` with llvm-mingw and its unixlib for
   macOS arm64. **1 to 2 days.** Most of that is the build. Taking upstream FEX plus Hadron's 12
   patches would lose athei's x87 work.
4. **Wire FEX into the prefix.** Install the DLL and unixlib where Wine finds them, and set
   `HKLM\Software\Microsoft\Wow64\x86` to `libwow64fex.dll`. Pick up Hadron's Wine patch 0007
   (`MEM_EXTENDED_PARAMETER_WINE_UNIX_JIT`) so athei's FEX gets `MAP_JIT` code buffers instead of
   page flipping. **Half a day, plus 1 day for 0007.**
5. **Test program.** A general 32-bit console program in `tests/`, built for i686: x87 and SSE
   loops that print checksums and timings. Run it with `FEX_X87REDUCEDPRECISION=0` and `=1`, and
   under the Rosetta runner. **Half a day.** That's the milestone, and the plan's open question on
   the gain gets its first numbers.

Total: about 5 to 9 days of agent work after the two decisions. DXMT for arm64 comes next: the
`aarch64` unix side with arm64 LLVM 15, `i386` and ARM64X DLLs, and `macdrv_functions` checked on the
new branch. Then ARM64EC for 64-bit games.

The biggest unknowns:

1. **The entitlement on this Mac.** It needs a paid developer account, which is the user's call. It's
   also unknown whether macOS 26.7.3 is enough or the Mac must go to 27. Upstream requires 27
   because of where 26.x puts the dyld shared cache. A small 32-bit exe based at 0x400000 probably
   avoids that (inferred), but WoW64 needs the whole low 4 GB free.
2. **Porting MR 12716 onto a Wine 11.0 base.** FEX's Windows side tracks current Wine interfaces
   (`__wine_unix_call_dispatcher_arm64ec`, the WoW64 CPU backend exports), so the gap may be more
   than the ten MR commits.
3. **Toolchain and JIT cost.** llvm-mingw must be accepted. Until patch 0007 is in, every compile
   flips page protections, and the win from reduced x87 precision is unmeasured until step 5.

## Open questions, before anything is built

- The gain, measured with general x87 and SSE benchmark programs (not one game's code) under FEX
  against Rosetta (step 5 above).
- x86port as the 32-bit CPU (the user's idea). x86port is the user's title-neutral x86-32 JIT with
  x64 and ARM64 backends; its README (2026-11-10) says ARM64 host qualification and exact x87 state
  are incomplete. Wine's WoW64 loads its 32-bit CPU from a DLL named under
  `HKLM\Software\Microsoft\Wow64\x86`, the seam `libwow64fex.dll` uses; x86port would need a
  WoW64 CPU DLL implementing that interface (`BTCpuSimulate` and its siblings) over its runtime.
  x86port is 32-bit today and gets extended to x86-64 (the user's call). 64-bit code under arm64 Wine runs as
  ARM64EC, so a 64-bit x86port also needs an ARM64EC emulator DLL (the seam `libarm64ecfex.dll`
  uses), with calls crossing between emulated x64 and native ARM64EC code.
- 64-bit without ARM64EC (the user's question). The alternative is the 32-bit WoW64 shape applied to
  64-bit: the process's whole PE side (the game and Wine's own x86-64 PE DLLs, DXMT's PE side
  included) runs inside x86port, and only Wine's unix side (ntdll's unix half, winemac, winemetal)
  is native arm64, crossed at syscalls and unix calls. One seam instead of ARM64EC's per-call
  interop; Wine's PE DLLs run emulated instead of native. Upstream Wine has no x86-64-PE over
  aarch64-unix mode: the fork needs a loader for it, the syscall and unix-call dispatch from the
  emulator, and mapping between x64 `CONTEXT` and the host's signals and exceptions. 64-bit Windows
  structures keep their layout on both sides, so the 32-bit WoW64 thunking isn't needed.
