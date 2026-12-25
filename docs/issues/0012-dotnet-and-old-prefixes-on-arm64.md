---
id: 12
title: ".NET Framework 4 does not install on the arm64 runner, and 32-bit programs die in a Rosetta-made prefix"
status: resolved
symptom: a Windows .NET or XNA game never opens a window on the arm64 runner; LIMBO closes at once in a prefix GE-Proton made
state_items: [S005, S010]
tags: [wine, fex, dotnet, prefix]
created: 2026-12-25
updated: 2026-12-25
---

# .NET Framework 4 and Rosetta-made prefixes on arm64

Both seen on the M2 with `wine-arm64-1a76d2f-fex-abc1333`, through `tests/desktop_run.py`.

## .NET Framework 4.0 does not install

Dust: An Elysian Tail (236090, Windows build) in a new prefix, with `fna/` copied from the x86_64 runner. fumarole runs
Steam's `dotNetFx40_Full_x86_x64.exe /q /norestart` first, and it never ends: no frame after 400 s.
The 64-bit `mscorsvw.exe` (NGen's worker) dies with "internal error in the .NET Runtime", exit code 80131506. Just before,
`map_fixed_area` and `allocate_virtual_memory` report "out of memory" for 0x20000 bytes at 0x20000. `winedbg --auto` and the
installer then wait. The two are not linked.

Cause of the crash: `clr.dll` reads the tick count from Windows' shared data page at its fixed address, 0x7ffe0320, and
macOS maps nothing below 4 GB for a 64-bit arm64 process. Wine keeps the page at 0x1007ffe0000 there. `tests/shared_data.c`
shows it without .NET. Wine now exports where the page is (`__wine_user_shared_data`), and FEX sends every address that is
constant in its block there when it translates the code. A load whose address only shows at run time faults, and FEX's fault
handler finishes it (`Source/Windows/Common/SharedDataPage.h`).

It takes fumarole's steps to see the crash: `mscoree` set to native, Wine's placeholder `mscoree.dll` files deleted, and the
installer told it runs on Windows XP. Without them it ends well and leaves out Microsoft's `mscoree.dll`.

The arm64 release carries `fna/` too.

## A Rosetta-made prefix

LIMBO (48000, 32-bit) in a prefix made by `GE-Proton11-12-macos-9` ends at once: "virtual_setup_exception stack overflow 1104
bytes", exit code 0. In a prefix the arm64 runner made it runs with picture and sound.

Any 32-bit program shows it. Two causes, both in Wine:

- The registry names the DLL that runs 32-bit code (`HKLM\Software\Microsoft\Wow64\x86`). The Rosetta runner writes
  `wow64cpu.dll`, which holds x86-64 code, and a prefix update keeps a value that is already there. So wow64.dll loaded that
  instead of FEX's `xtajit.dll`. `wow64: get_cpu_dll_name` now skips that name on arm64.
- `system32` has no `xtajit64.dll` until the update has copied it, so the services that start before (RpcSs, plugplay and
  others) ended with c0000135, and COM was missing for that first session. `ntdll: load_arm64ec_module` now takes it from the runner.
  The first try looked in `x86_64-windows`, which the arm64 runner lacks, and `smoke.sh` passed because its running session
  still held the DLL in memory. It ends the session first now, and `ntdll: pe_dir` names `aarch64-windows`. In a copy of a
  prefix made by the Rosetta runner, every service starts during the first update.

`tests/arm64/smoke.sh` puts a prefix in both states and runs a program in each.

Limit: the way back is closed. Once the arm64 runner has made or updated a prefix, the Rosetta runner can't start in it
("could not load kernel32.dll, status c000007b"), since its Wine rejects arm64 system files. The files of the games and their
saves are untouched, but a Rosetta run needs a prefix of its own.

fumarole gives each kind of runner its own since `05b1a95` (`prefix`, and `prefix-arm64` or `prefix-x86_64` beside it, with
the same saves), so `tests/desktop_run.py` leaves making and picking it to fumarole. Seen 2026-12-25 on a copy of an
arm64-made prefix: LIMBO shows its first frames on `GE-Proton11-12-macos-14` in a new `prefix-x86_64`, and the arm64 prefix's
registry is unchanged. LIMBO was not run on the arm64 runner in a Rosetta-made prefix, which fumarole no longer does.

## Released

`wine-arm64-df571d4-fex-829c048`, checked on the M2 on 2026-12-25. .NET 4.0 installed in 125 s on the build before it, which differs only in where the
services' DLL is looked for. On this one a .NET program runs in 32 and 64 bits, and Dust plays its opening video and reaches
its title screen with sound. A copy of a Rosetta-made prefix updates with every service started but winebth (Bluetooth).

`wineboot -u` by hand in a prefix with .NET waits at a message box of Microsoft's `mscoree.dll`, which Wine registers. With
`WINEDLLOVERRIDES="mscoree=;mshtml="`, as fumarole sets it, the update takes 7 s.
