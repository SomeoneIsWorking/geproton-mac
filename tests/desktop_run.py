#!/usr/bin/env -S python3 -I
"""Run a Steam game through fumarole without touching the user's desktop, and keep its frames.

  desktop_run.py [--wine WINE] [--size WxH] [--seconds N] [--frames N] [--every N] [--out DIR] APPID

The game runs inside a Wine virtual desktop (`explorer /desktop=runnermac,WxH`, through fumarole's
--wrapper), so it never changes the display mode or covers the screen. A stand-in for Painted Wall's
embed socket answers winemac's hello with the same size, so every window stays transparent, behind
the user's windows, ignores the mouse and never becomes key, and the app never takes the foreground.

The picture comes from the frame probes into OUT/frames: DXMT's (DXMT_FRAME_DUMP, every present on
Metal) and winemac's (WINEMAC_FRAME_DUMP, OpenGL swaps). The run ends, through fumarole's own stop
(SIGTERM to its PID, which ends the prefix's Wine session), once --frames frames are saved or after
--seconds. Output in OUT: game.log (fumarole and Wine output) and frames/*.ppm.

Exits 0 if at least one frame was saved.
"""
import argparse, json, os, pathlib, signal, socket, subprocess, sys, tempfile, threading, time

ROOT = pathlib.Path(__file__).resolve().parent.parent
RUNNER = pathlib.Path.home() / "Library/Application Support/Painted Wall/wine/runners/GE-Proton11-12-macos-x86_64"


def wrap():
    """Called by fumarole in place of wine: run its arguments inside the virtual desktop."""
    wine = os.environ["DESKTOP_RUN_WINE"]
    desktop = f"/desktop=runnermac,{os.environ['DESKTOP_RUN_SIZE']}"
    os.execv(wine, [wine, "explorer", desktop, *sys.argv[1:]])


def serve_embed(srv, width, height):
    """Answer each winemac hello with the screen size; ignore everything else it reports."""
    def client(conn):
        buf = b""
        with conn:
            while data := conn.recv(65536):
                buf += data
                while b"\n" in buf:
                    line, buf = buf.split(b"\n", 1)
                    if b'"hello"' in line:
                        conn.sendall((json.dumps({"screen": {"width": width, "height": height, "scale": 1}}) + "\n").encode())

    while True:
        try:
            conn, _ = srv.accept()
        except OSError:
            return
        threading.Thread(target=client, args=(conn,), daemon=True).start()


def main():
    if os.environ.get("DESKTOP_RUN_WINE") and not (len(sys.argv) > 1 and sys.argv[1] in ("-h", "--help")):
        wrap()
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("appid")
    ap.add_argument("--wine", default=str(RUNNER / "bin/wine"), help="the runner's bin/wine (default: Painted Wall's runner)")
    ap.add_argument("--size", default="1280x720", help="virtual desktop and screen size (default 1280x720)")
    ap.add_argument("--seconds", type=float, default=60, help="stop after this long (default 60)")
    ap.add_argument("--frames", type=int, default=4, help="stop once this many frames are saved (default 4)")
    ap.add_argument("--every", type=int, default=60, help="save every Nth shown frame (default 60)")
    ap.add_argument("--out", help="output folder (default: a new folder under scratch/desktop-run/)")
    a = ap.parse_args()
    width, height = (int(v) for v in a.size.split("x"))

    if a.out:
        out = pathlib.Path(a.out).resolve()
        out.mkdir(parents=True, exist_ok=True)
    else:
        base = ROOT / "scratch/desktop-run"
        base.mkdir(parents=True, exist_ok=True)
        out = pathlib.Path(tempfile.mkdtemp(prefix=f"{a.appid}-", dir=base))
    frames = out / "frames"
    frames.mkdir(exist_ok=True)

    sock_dir = tempfile.mkdtemp(prefix="dr", dir=out)
    sock_path = os.path.join(sock_dir, "s")
    srv = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
    srv.bind(sock_path)
    os.chmod(sock_path, 0o600)
    srv.listen(8)
    threading.Thread(target=serve_embed, args=(srv, width, height), daemon=True).start()

    env = dict(os.environ, DESKTOP_RUN_WINE=a.wine, DESKTOP_RUN_SIZE=a.size, PAINTEDWALL_EMBED_SOCKET=sock_path,
               WINEMAC_FRAME_DUMP=str(frames), WINEMAC_FRAME_DUMP_EVERY=str(a.every),
               DXMT_FRAME_DUMP=str(frames), DXMT_FRAME_DUMP_EVERY=str(a.every))
    log = out / "game.log"
    cmd = ["fumarole", "launch", a.appid, "--wine", a.wine, "--wrapper", str(pathlib.Path(__file__).resolve()),
           "--log", str(out / "steamclient.log")]
    with open(log, "w") as logf:
        game = subprocess.Popen(cmd, env=env, stdout=logf, stderr=subprocess.STDOUT)
    print(f"fumarole pid {game.pid}, output in {out}", flush=True)

    start = time.time()
    reason = "fumarole exited"
    while game.poll() is None:
        saved = len(list(frames.glob("*.ppm")))
        if saved >= a.frames:
            reason = f"{saved} frames saved"
            break
        if time.time() - start > a.seconds:
            reason = f"{a.seconds:.0f} s passed"
            break
        time.sleep(1)
    if game.poll() is None:
        game.send_signal(signal.SIGTERM)
        try:
            game.wait(30)
        except subprocess.TimeoutExpired:
            print(f"fumarole pid {game.pid} still running 30 s after SIGTERM", flush=True)
    srv.close()
    saved = sorted(frames.glob("*.ppm"), key=os.path.getmtime)
    print(f"stopped: {reason} after {time.time() - start:.0f} s; fumarole exit {game.returncode}", flush=True)
    for line in log.read_text(errors="replace").splitlines():
        if "frame-dump:" in line:
            print(line)
    print(f"{len(saved)} frames in {frames}")
    return 0 if saved else 1


if __name__ == "__main__":
    sys.exit(main())
