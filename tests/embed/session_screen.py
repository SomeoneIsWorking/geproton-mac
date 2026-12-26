#!/usr/bin/env python3
"""Check that a game in openSU's window gets openSU's screen when the Wine session was started before it.

  uv run --frozen python tests/embed/session_screen.py --wine WINE --exe screen_size64.exe --prefix DIR

Starts the prefix's session without the embed socket, as openSU does ahead of a game, then runs tests/screen_size.c
twice through tests/embed/client.py with screens of 1280x769 and 1100x700. Prints what each run got; exits 0 when both
got openSU's screen. Everything stays hidden, and the session is ended through `wineserver -k` on the prefix.
"""
import argparse, os, pathlib, re, subprocess, sys

ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
ap.add_argument("--wine", required=True, help="the runner's bin/wine")
ap.add_argument("--exe", required=True, help="tests/screen_size.c, built")
ap.add_argument("--prefix", required=True, help="a prefix for the test, made when missing")
a = ap.parse_args()

env = dict(os.environ, WINEPREFIX=a.prefix, WINEDEBUG=os.environ.get("WINEDEBUG", "-all"), WINEMAC_BACKGROUND="1",
           WINEDLLOVERRIDES="mscoree,mshtml=")
env.pop("OPENSU_EMBED_SOCKET", None)
client = pathlib.Path(__file__).with_name("client.py")
subprocess.run([a.wine, "wineboot", "-u"], env=env, check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
holder = subprocess.Popen([a.wine, "cmd", "/k"], env=env, stdin=subprocess.PIPE, stdout=subprocess.DEVNULL,
                          stderr=subprocess.DEVNULL)
failed = False
try:
    first = subprocess.run([a.wine, a.exe], env=env, capture_output=True, text=True, timeout=60).stdout.strip()
    print(f"without openSU: {first}", flush=True)
    for size in ("1280x769", "1100x700"):
        run = subprocess.run([sys.executable, str(client), "--screen", size, "--seconds", "30", "--", a.wine, a.exe],
                             env=env, capture_output=True, text=True, timeout=60)
        got = re.search(r"screen (\d+x\d+), largest mode (\d+x\d+)", run.stdout)
        good = got is not None and got.groups() == (size, size)
        failed |= not good
        print(f"openSU's screen {size}: {got.group(0) if got else 'no answer'}{'' if good else '  WRONG'}", flush=True)
finally:
    subprocess.run([pathlib.Path(a.wine).with_name("wineserver"), "-k"], env=env, check=False)
    holder.wait(timeout=30)
sys.exit(failed)
