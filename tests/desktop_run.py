#!/usr/bin/env -S python3 -I
"""Run a Steam game or a Windows program without touching the user's desktop, and keep its frames.

  desktop_run.py [--wine WINE] [--size WxH] [--seconds N] [--frames N] [--every N] [--out DIR] APPID
  desktop_run.py --exe PROGRAM [--prefix DIR] [--arg ARG ...] [options]
  desktop_run.py --plain ... (either form)

The game runs inside a Wine virtual desktop, so it never changes the display mode or covers the
screen: `explorer /desktop=runnermac,WxH` through fumarole's --wrapper for a Steam game, and for --exe
the prefix's own desktop setting (HKCU\\Software\\Wine\\Explorer), so the program keeps Wine's stdout.
A stand-in for openSU's embed socket (OPENSU_EMBED_SOCKET) answers winemac's hello with the same size
and prints "embed: hello answered", so every window stays transparent, behind the user's windows,
ignores the mouse and never becomes key, and the app never takes the foreground.

With --plain the program's windows sit on the plain desktop as they would outside openSU, with
no virtual desktop and no embed socket, held behind the user's windows by WINEMAC_BACKGROUND=1: never
key, clicks pass through, no activation, and the pointer is never warped, clipped or hidden. Each
presented window's Wine rect and shown frame are logged (Wine's `present` channel, in game.log).

The picture comes from the frame probes into OUT/frames: DXMT's (DXMT_FRAME_DUMP, every present on
Metal) and winemac's (WINEMAC_FRAME_DUMP, OpenGL swaps). The run ends, through fumarole's own stop
(SIGTERM to its PID, which ends the prefix's Wine session), or for --exe through `wineserver -k` on
its prefix, once --frames frames are saved, after --seconds, or when the program exits. Output in
OUT: game.log (fumarole, Wine and program output) and frames/*.ppm; for --exe the end of game.log is
printed too.

A Steam run never uploads cloud saves. fumarole's stop ends every game in its shared prefix, so a Steam
run first waits while a Wine session is live there (a game the user started) and never stops it.
FUMAROLE_DATA_DIR gives it a data folder, and so a prefix, of its own; a missing prefix is made first.

Exits 0 if at least one frame was saved.
"""
import argparse, json, os, pathlib, shutil, signal, socket, subprocess, sys, tempfile, threading, time

ROOT = pathlib.Path(__file__).resolve().parent.parent
RUNNERS = pathlib.Path.home() / "Library/Application Support/openSU/wine/runners"


def default_wine():
    """bin/wine of the runner installed last in openSU's runners folder, or that folder's path if it has none."""
    runners = sorted((p for p in RUNNERS.glob("*/bin/wine") if p.is_file()), key=lambda p: p.stat().st_mtime)
    return str(runners[-1]) if runners else str(RUNNERS / "<runner>/bin/wine")


def wrap():
    """Called by fumarole in place of wine: run its arguments inside the virtual desktop."""
    wine = os.environ["DESKTOP_RUN_WINE"]
    size = os.environ.get("DESKTOP_RUN_SIZE")
    if not size:
        os.execv(wine, [wine, *sys.argv[1:]])
    os.execv(wine, [wine, "explorer", f"/desktop=runnermac,{size}", *sys.argv[1:]])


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
                        print(f"embed: hello answered with {width}x{height}", flush=True)
                        conn.sendall((json.dumps({"screen": {"width": width, "height": height, "scale": 1}}) + "\n").encode())

    while True:
        try:
            conn, _ = srv.accept()
        except OSError:
            return
        threading.Thread(target=client, args=(conn,), daemon=True).start()


def prefix_session_live(prefix):
    """True while a wineserver serves PREFIX: Wine's socket for it, named by the folder's device and inode, accepts."""
    st = os.stat(prefix)
    sock_path = f"/tmp/.wine-{os.getuid()}/server-{st.st_dev:x}-{st.st_ino:x}/socket"
    with socket.socket(socket.AF_UNIX, socket.SOCK_STREAM) as s:
        try:
            s.connect(sock_path)
        except OSError:
            return False
    return True


def shared_prefix():
    data = os.environ.get("FUMAROLE_DATA_DIR") or str(pathlib.Path.home() / "Library/Application Support/fumarole")
    return pathlib.Path(data) / "prefix"


def wait_for_shared_prefix():
    """Waits until no Wine session runs in fumarole's shared prefix, since its stop would end that game too."""
    prefix = shared_prefix()
    if not prefix.is_dir():
        return
    if prefix_session_live(prefix):
        print(f"waiting: a Wine session is running in {prefix}", flush=True)
        while prefix_session_live(prefix):
            time.sleep(5)


def make_shared_prefix(wine):
    """Sets up a missing shared prefix without the Mono and Gecko offers, whose dialogs a hidden run would wait on for ever."""
    prefix = shared_prefix()
    if (prefix / "system.reg").is_file():
        return
    prefix.mkdir(parents=True, exist_ok=True)
    env = dict(os.environ, WINEPREFIX=str(prefix), WINEDLLOVERRIDES="mscoree,mshtml=", WINEDEBUG="-all", WINEMAC_BACKGROUND="1")
    subprocess.run([wine, "wineboot", "-i"], env=env, check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    subprocess.run([str(pathlib.Path(wine).with_name("wineserver")), "-k"], env=env, check=False)


def main():
    if os.environ.get("DESKTOP_RUN_WINE") and not (len(sys.argv) > 1 and sys.argv[1] in ("-h", "--help")):
        wrap()
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("appid", nargs="?", help="the Steam app to launch through fumarole")
    ap.add_argument("--exe", help="run this Windows program instead of a Steam game")
    ap.add_argument("--arg", action="append", default=[], help="an argument for the --exe program (repeatable)")
    ap.add_argument("--prefix", default=str(ROOT / "scratch/desktop-run/prefix"),
                    help="the Wine prefix for --exe (default scratch/desktop-run/prefix, made on first use)")
    ap.add_argument("--wine", default=default_wine(),
                    help="the runner's bin/wine (default: the runner installed last in openSU's runners folder)")
    ap.add_argument("--size", default="1280x720", help="virtual desktop and screen size (default 1280x720)")
    ap.add_argument("--plain", action="store_true",
                    help="no virtual desktop or embed: windows on the plain desktop, held behind the user's")
    ap.add_argument("--seconds", type=float, default=60, help="stop after this long (default 60)")
    ap.add_argument("--frames", type=int, default=4, help="stop once this many frames are saved (default 4)")
    ap.add_argument("--every", type=int, default=60, help="save every Nth shown frame (default 60)")
    ap.add_argument("--out", help="output folder (default: a new folder under scratch/desktop-run/)")
    a = ap.parse_args()
    if bool(a.appid) == bool(a.exe):
        ap.error("give either APPID or --exe")
    width, height = (int(v) for v in a.size.split("x"))
    if a.appid:
        wait_for_shared_prefix()
        make_shared_prefix(a.wine)

    if a.out:
        out = pathlib.Path(a.out).resolve()
        out.mkdir(parents=True, exist_ok=True)
    else:
        base = ROOT / "scratch/desktop-run"
        base.mkdir(parents=True, exist_ok=True)
        name = a.appid or pathlib.Path(a.exe).stem
        out = pathlib.Path(tempfile.mkdtemp(prefix=f"{name}-", dir=base))
    frames = out / "frames"
    frames.mkdir(exist_ok=True)

    env = dict(os.environ, DESKTOP_RUN_WINE=a.wine, WINEMAC_FRAME_DUMP=str(frames),
               WINEMAC_FRAME_DUMP_EVERY=str(a.every), DXMT_FRAME_DUMP=str(frames), DXMT_FRAME_DUMP_EVERY=str(a.every))
    srv = sock_dir = None
    if a.plain:
        env.update(WINEMAC_BACKGROUND="1", WINEDEBUG=os.environ.get("WINEDEBUG", "-all,trace+present"))
        env.pop("OPENSU_EMBED_SOCKET", None)
    else:
        # a socket path is capped at 104 bytes on macOS, so it lives in a short folder of its own, not in OUT
        sock_dir = tempfile.mkdtemp(prefix="dr")
        sock_path = os.path.join(sock_dir, "s")
        srv = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
        srv.bind(sock_path)
        os.chmod(sock_path, 0o600)
        srv.listen(8)
        threading.Thread(target=serve_embed, args=(srv, width, height), daemon=True).start()
        env.update(DESKTOP_RUN_SIZE=a.size, OPENSU_EMBED_SOCKET=sock_path)
    log = out / "game.log"
    if a.exe:
        exe = pathlib.Path(a.exe).resolve()
        # no hidden "install Mono/Gecko?" dialog for a new prefix to wait on
        env.setdefault("WINEDLLOVERRIDES", "mscoree,mshtml=")
        env.update(WINEPREFIX=a.prefix, WINEDEBUG=env.get("WINEDEBUG", "-all"),
                   MVK_CONFIG_LOG_LEVEL=os.environ.get("MVK_CONFIG_LOG_LEVEL", "1"))
        if a.plain:
            subprocess.run([a.wine, "reg", "delete", r"HKCU\Software\Wine\Explorer", "/v", "Desktop", "/f"], env=env,
                           check=False, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        else:
            for key, name, value in ((r"HKCU\Software\Wine\Explorer", "Desktop", "runnermac"),
                                     (r"HKCU\Software\Wine\Explorer\Desktops", "runnermac", a.size)):
                subprocess.run([a.wine, "reg", "add", key, "/v", name, "/d", value, "/f"], env=env, check=True,
                               stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        cmd = [a.wine, str(exe), *a.arg]
        cwd, what = exe.parent, "wine"
    else:
        cmd = ["fumarole", "launch", a.appid, "--wine", a.wine, "--wrapper", str(pathlib.Path(__file__).resolve()),
               "--log", str(out / "steamclient.log"), "--no-cloud-upload"]
        cwd, what = None, "fumarole"
    with open(log, "w") as logf:
        game = subprocess.Popen(cmd, env=env, cwd=cwd, stdout=logf, stderr=subprocess.STDOUT)
    print(f"{what} pid {game.pid}, output in {out}", flush=True)

    start = time.time()
    reason = f"{what} exited"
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
        if a.exe:
            wineserver = pathlib.Path(a.wine).with_name("wineserver")
            subprocess.run([str(wineserver), "-k"], env=env, check=False)
        else:
            game.send_signal(signal.SIGTERM)
        try:
            game.wait(30)
        except subprocess.TimeoutExpired:
            print(f"{what} pid {game.pid} still running 30 s after stopping it", flush=True)
    if srv:
        srv.close()
        shutil.rmtree(sock_dir)
    saved = sorted(frames.glob("*.ppm"), key=os.path.getmtime)
    print(f"stopped: {reason} after {time.time() - start:.0f} s; {what} exit {game.returncode}", flush=True)
    lines = log.read_text(errors="replace").splitlines()
    for line in lines if not a.exe else lines[-80:]:
        if a.exe or "frame-dump:" in line:
            print(line)
    print(f"{len(saved)} frames in {frames}")
    return 0 if saved else 1


if __name__ == "__main__":
    sys.exit(main())
