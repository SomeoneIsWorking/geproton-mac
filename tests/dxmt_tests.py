#!/usr/bin/env -S python3 -I
"""Build the DXMT fork's own test programs (tests/d3d8, d3d9, ddraw) with mingw-w64 and run each on a runner.

  dxmt_tests.py --dxmt CHECKOUT --runner DIR [--out DIR]

Every program runs through tests/desktop_run.py: in a virtual desktop behind the user's windows, never
focused, in a prefix and HOME of the run's own under OUT. OUT/results.txt gets one block per program:
its exit code and what it printed, with the addresses and times in log lines blanked, so that two runners' files can be
compared with diff. The 32-bit programs are skipped, by name, on a runner without a 32-bit side. The frame probe's pictures stay in OUT/<program>/frames. The prefix is removed at
the end.

Exits 0 if every program exited 0.
"""
import argparse, os, pathlib, re, shutil, subprocess, sys

HERE = pathlib.Path(__file__).resolve().parent
# source, compiler targets, libraries, as each file's own header comment gives them
PROGRAMS = [
    ("d3d8/d3d8_triangle.c", ("i686", "x86_64"), ("gdi32",)),
    ("d3d9/d3d9_triangle.c", ("i686", "x86_64"), ("d3d9", "gdi32")),
    ("d3d9/d3d9_fixed_function.c", ("i686", "x86_64"), ("d3d9", "gdi32")),
    ("d3d9/d3d9_shaders.c", ("i686", "x86_64"), ("d3d9", "gdi32")),
    ("d3d9/d3d9_textures.c", ("i686", "x86_64"), ("d3d9", "gdi32")),
    ("d3d9/d3d9_threads.c", ("i686", "x86_64"), ("d3d9", "gdi32")),
    ("d3d9/d3d9_queries.c", ("i686", "x86_64"), ("d3d9", "gdi32")),
    ("ddraw/ddraw_surfaces.c", ("i686",), ("ddraw", "gdi32")),
    ("ddraw/ddraw_d3d7.c", ("i686",), ("ddraw", "gdi32")),
]


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--dxmt", required=True, type=pathlib.Path, help="a checkout of the DXMT fork")
    ap.add_argument("--runner", required=True, type=pathlib.Path, help="the packaged runner to test")
    ap.add_argument("--out", type=pathlib.Path, default=HERE.parent / "scratch/dxmt-tests",
                    help="output folder (default scratch/dxmt-tests)")
    a = ap.parse_args()
    out = a.out.resolve()
    shutil.rmtree(out, ignore_errors=True)
    home, exes = out / "home", out / "exe"
    home.mkdir(parents=True)
    exes.mkdir()
    env = dict(os.environ, HOME=str(home), WINEDLLOVERRIDES="mscoree,mshtml=")
    wine = a.runner.resolve() / "bin/wine"
    has32 = (a.runner / "lib/wine/i386-windows").is_dir()
    failed, blocks = [], []
    for source, targets, libs in PROGRAMS:
        for target in targets:
            name = pathlib.Path(source).stem + ("32" if target == "i686" else "64")
            if target == "i686" and not has32:
                print(f"{name}: skipped, the runner has no 32-bit side", flush=True)
                continue
            exe = exes / f"{name}.exe"
            subprocess.run([f"{target}-w64-mingw32-gcc", "-O1", "-o", exe, a.dxmt / "tests" / source,
                            *(f"-l{lib}" for lib in libs)], check=True, stderr=subprocess.DEVNULL)
            run = subprocess.run([sys.executable, "-I", HERE / "desktop_run.py", "--exe", exe, "--wine", wine,
                                  "--prefix", out / "prefix", "--out", out / name, "--frames", "100000",
                                  "--every", "1", "--seconds", "120"], env=env, text=True, capture_output=True)
            code = re.search(r"wine exit (-?\d+)", run.stdout)
            code = code.group(1) if code else f"none ({run.stderr.strip()[-300:]})"
            log = out / name / "game.log"
            text = log.read_text(errors="replace") if log.exists() else ""
            lines = [line for line in text.splitlines() if "frame-dump:" not in line]
            # pixel values stay; pointers and thread ids only appear in DXMT's and Wine's own log lines
            log_line = re.compile(r"^(warn|info|err|fixme|trace|[0-9a-f]{4}):")
            text = "\n".join(re.sub(r"0x[0-9a-fA-F]{6,}|^[0-9a-f]{4}:|\d+(\.\d+)? ?ms", "#", line)
                             if log_line.match(line) else line for line in lines)
            blocks.append(f"== {name}: exit {code}\n{text}\n")
            if code != "0":
                failed.append(name)
            print(f"{name}: exit {code}", flush=True)
    (out / "results.txt").write_text("\n".join(blocks))
    shutil.rmtree(out / "prefix", ignore_errors=True)
    shutil.rmtree(home, ignore_errors=True)
    print(f"{len(blocks) - len(failed)} of {len(blocks)} passed; {out / 'results.txt'}")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
