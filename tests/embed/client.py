"""Stand-in for openSU's side of the embedding socket (openSU docs/plans/mac-wine-embed.md).

  uv run --frozen python tests/embed/client.py [--screen WxH] [--seconds N] [--inputs | --cursor | --capture | --menu | --click X,Y | --live]
      [--inputs-at S] -- <command...>

Listens on a Unix socket, starts the command with OPENSU_EMBED_SOCKET set and prints every message
winemac sends ("<-") and what it sends back ("->"). It answers hello with the screen size and the
focus, as openSU does. It hosts nothing and captures nothing; the picture is checked through the frame probe (tests/desktop_run.py).

--inputs-at S seconds after the first window reports a context, it sends one script to that window:
  --inputs  focus, the keys a and b, a left click at (50,60), a wheel click down, a screen change to
            1600x900 and a right click at (10,10);
  --cursor  each move as openSU sends it while the game hides its cursor, both "mouse" and
            "relative" (game-window points), with tests/embed_input.c's keys switching the game's
            cursor state between checkpoints. Each checkpoint is a left click; the program prints
            where it landed, and this prints the expected place ("expect click at X,Y");
  --capture moves for "embed_input.exe SECONDS capture" or "share": the motion DirectInput got must be the motion sent;
  --menu    for "embed_input.exe SECONDS full": a full-screen game keeps the pointer in only when it clips it itself, and
            holds it when it hides its cursor. The exit code is 1 when the reported states are others;
  --click   a move to X,Y and a left click there, such as on a message box's OK;
  --live    lines on standard input as they come: "key CODE [SECONDS]" (a macOS key code, 36 is Return)
            holds that key, "click X,Y" clicks there, "focus on|off" is the player switching app, "end" ends the command.
WINECOREAUDIO_DUMP must name an existing folder, since without one the sound plays aloud.
The command's own output is printed at the end. Exits 0 when the command ran (--menu: and passed).
"""
import argparse, json, os, select, socket, subprocess, sys, tempfile, time

ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
ap.add_argument("--screen", default="1280x720", help="the screen size sent in answer to hello")
ap.add_argument("--seconds", type=float, default=25, help="end the command after this long")
mode = ap.add_mutually_exclusive_group()
mode.add_argument("--inputs", action="store_true", help="send focus, keys, clicks, the wheel and a screen change")
mode.add_argument("--click", metavar="X,Y", help="one left click there in the first window, as openSU sends it")
mode.add_argument("--cursor", action="store_true", help="check that each move is applied once (see above)")
mode.add_argument("--capture", action="store_true", help="check that a game holding the mouse gets its motion (see above)")
mode.add_argument("--menu", action="store_true", help="check that a full-screen window alone does not confine the pointer (see above)")
mode.add_argument("--live", action="store_true", help="send the keys and clicks read from standard input (see above)")
ap.add_argument("--inputs-at", type=float, default=3, help="seconds after the first window reports a context")
ap.add_argument("cmd", nargs=argparse.REMAINDER, help="the command to run, after --")
a = ap.parse_args()
cmd = a.cmd[1:] if a.cmd and a.cmd[0] == "--" else a.cmd
if not cmd:
    ap.error("no command")
sound = os.environ.get("WINECOREAUDIO_DUMP", "")
if not (os.path.isdir(sound) and os.access(sound, os.W_OK)):
    ap.error("WINECOREAUDIO_DUMP must be an existing, writable folder, or the sound plays aloud")
sw, sh = (int(v) for v in a.screen.split("x"))

work = tempfile.mkdtemp(prefix="emb", dir=os.environ.get("EMBED_WORK"))
path = os.path.join(work, "s")
srv = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
srv.bind(path)
os.chmod(path, 0o600)
srv.listen(4)
out = open(path + ".out", "w")
game = subprocess.Popen(cmd, env=dict(os.environ, OPENSU_EMBED_SOCKET=path), stdout=out, stderr=subprocess.STDOUT)
print(f"socket {path}, game pid {game.pid}", flush=True)

conns, bufs = [], {}
pointers = []
target = inputs_at = None
area = 0
start = time.time()


def send(c, msg):
    print("->", json.dumps(msg), flush=True)
    c.sendall((json.dumps(msg) + "\n").encode())


def key(c, code, ch):
    send(c, {"key": {"down": True, "keycode": code, "chars": ch, "modifiers": 0, "repeat": False}})
    send(c, {"key": {"down": False, "keycode": code, "chars": ch, "modifiers": 0, "repeat": False}})
    time.sleep(0.5)


def click(c, window, at):
    x, y = map(float, at.split(","))
    for buttons in (0, 1, 0):
        send(c, {"mouse": {"window": window, "x": x, "y": y, "buttons": buttons}})
        time.sleep(0.05)


def do_live(c, window, line):
    what, *rest = line.split()
    if what == "key":
        chars = {36: "\r", 53: "\x1b", 49: " "}.get(int(rest[0]), "")
        for down in (True, False):
            send(c, {"key": {"down": down, "keycode": int(rest[0]), "chars": chars, "modifiers": 0, "repeat": False}})
            time.sleep(float(rest[1]) if down and len(rest) > 1 else 0.15)
    elif what == "click":
        click(c, window, rest[0])
    elif what == "focus":
        send(c, {"focus": rest[0] == "on"})
    return what != "end"


def do_inputs(c, window):
    send(c, {"focus": True})
    time.sleep(0.3)
    for code, ch in ((0, "a"), (11, "b")):
        key(c, code, ch)
    send(c, {"mouse": {"window": window, "x": 50, "y": 60, "buttons": 0}})
    send(c, {"mouse": {"window": window, "x": 50, "y": 60, "buttons": 1}})
    send(c, {"mouse": {"window": window, "x": 50, "y": 60, "buttons": 0}})
    send(c, {"scroll": {"window": window, "dx": 0, "dy": -1, "precise": False}})
    time.sleep(0.5)
    send(c, {"screen": {"width": 1600, "height": 900, "scale": 2}})
    time.sleep(0.5)
    send(c, {"mouse": {"window": window, "x": 10, "y": 10, "buttons": 2}})
    send(c, {"mouse": {"window": window, "x": 10, "y": 10, "buttons": 0}})


def do_cursor(c, window):
    """The client area starts at the window's content origin; embed_input prints clicks in client coords."""
    def move(x, y, dx, dy):
        send(c, {"mouse": {"window": window, "x": x, "y": y, "buttons": 0}})
        send(c, {"relative": {"dx": dx, "dy": dy}})

    def click(x, y, expect):
        send(c, {"mouse": {"window": window, "x": x, "y": y, "buttons": 1}})
        send(c, {"mouse": {"window": window, "x": x, "y": y, "buttons": 0}})
        print(f"expect click at {expect[0]},{expect[1]}", flush=True)
        time.sleep(0.5)

    send(c, {"focus": True})
    time.sleep(0.5)
    move(50, 60, 5, 5)                    # cursor shown, not captured: the position only
    click(50, 60, (50, 60))
    key(c, 4, "h")                        # the game hides its cursor (ShowCursor FALSE), no capture
    move(70, 80, 3, 3)
    click(70, 80, (70, 80))
    key(c, 8, "c")                        # the game clips the cursor to its client area
    move(0, 0, 2.5, 2.5)                  # relative only; fractions carry: 2 then 3
    move(0, 0, 2.5, 2.5)
    click(0, 0, (75, 85))
    move(0, 0, -1000, 0)                  # held at the clip's left edge
    click(0, 0, (0, 85))
    key(c, 32, "u")                       # clip released, still hidden: the position again
    move(20, 30, 9, 9)
    click(20, 30, (20, 30))
    key(c, 13, "w")                       # the hidden cursor warped to (100,100): mouselook capture
    move(0, 0, 4, 0)
    click(0, 0, (104, 100))
    key(c, 1, "s")                        # cursor shown: capture ends
    move(30, 40, 7, 7)
    click(30, 40, (30, 40))
    move(200, 90, 0, 0)                   # moves with no click after them reach the game on their own
    move(220, 110, 0, 0)
    time.sleep(0.5)
    print("expect last move at 220,110", flush=True)
    key(c, 46, "m")                       # the game prints the last move it was sent
    print("expect the cursor hidden", flush=True)
    key(c, 11, "b")                       # a blank cursor counts as hidden


def do_menu(c, window):
    # A new window's cursor counts as hidden until the first move.
    send(c, {"mouse": {"window": window, "x": 90, "y": 100, "buttons": 0}})
    time.sleep(0.5)
    for step, (code, ch) in enumerate(((37, "l"), (32, "u"), (4, "h"), (1, "s"))):
        key(c, code, ch)
        time.sleep(2)                     # Wine clips a full-screen window again a second after a release
        for x in (100, 110):              # the game sets its cursor as the mouse moves
            send(c, {"mouse": {"window": window, "x": x + step, "y": 100, "buttons": 0}})
            send(c, {"relative": {"dx": 10, "dy": 0}})
            time.sleep(0.3)


def do_capture(c, window):
    """The pointer stays where it is, as when it is held or at the screen's edge; only the motion goes on."""
    def move(dx, dy, buttons=0):
        send(c, {"mouse": {"window": window, "x": 200, "y": 150, "buttons": buttons}})
        send(c, {"relative": {"dx": dx, "dy": dy}})
        time.sleep(0.05)

    send(c, {"focus": True})
    time.sleep(0.5)
    move(0, 0)
    time.sleep(0.5)
    key(c, 46, "m")
    for _ in range(10):
        move(10, -4)
    move(5, 5, buttons=3)
    move(0, 0)
    time.sleep(0.3)
    print("expect directinput to have moved by 105,-35 more, with buttons 3", flush=True)
    key(c, 46, "m")


try:
    while time.time() - start < a.seconds and game.poll() is None:
        r, _, _ = select.select([srv] + conns + ([sys.stdin] if a.live and target else []), [], [], 0.2)
        if sys.stdin in r:
            r.remove(sys.stdin)
            line = sys.stdin.readline()
            if not line or line.strip() and not do_live(*target, line):
                break
        for s in r:
            if s is srv:
                c, _ = srv.accept()
                conns.append(c)
                bufs[c] = b""
                continue
            data = s.recv(65536)
            if not data:
                conns.remove(s)
                if target and target[0] is s:
                    target = inputs_at = None
                continue
            bufs[s] += data
            while b"\n" in bufs[s]:
                line, bufs[s] = bufs[s].split(b"\n", 1)
                print("<-", line.decode(), flush=True)
                msg = json.loads(line)
                if "pointer" in msg:
                    pointers.append(msg["pointer"])
                if "hello" in msg:
                    send(s, {"screen": {"width": sw, "height": sh, "scale": 2}})
                    send(s, {"focus": True})
                elif msg.get("context") and (target is None or msg["width"] * msg["height"] > area):
                    # the largest one, not the launcher's
                    area = msg["width"] * msg["height"]
                    inputs_at = inputs_at or (time.time() + a.inputs_at if target is None else None)
                    target = (s, msg["window"])
                elif msg.get("gone") and target == (s, msg["window"]):
                    target = inputs_at = None  # such as Wine's box while it updates a prefix
        if inputs_at and time.time() >= inputs_at:
            inputs_at = None
            if a.inputs:
                do_inputs(*target)
            elif a.cursor:
                do_cursor(*target)
            elif a.capture:
                do_capture(*target)
            elif a.menu:
                do_menu(*target)
            elif a.click:
                click(*target, a.click)
finally:
    time.sleep(1)
    if game.poll() is None:
        game.terminate()
        game.wait()
    out.close()
    print("game output:", flush=True)
    sys.stdout.write(open(path + ".out").read())
if a.menu:
    expected = ["confined", "free", "held", "free"]
    print(f"pointer states {pointers}, expected at the end {expected}: {'ok' if pointers[-4:] == expected else 'WRONG'}")
    sys.exit(pointers[-4:] != expected)
