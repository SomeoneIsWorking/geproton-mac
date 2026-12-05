#!/usr/bin/env python3 -I
"""Stand-in for Painted Wall's side of the embedding socket (Painted Wall docs/plans/mac-wine-embed.md).

  client.py [--tools DIR] [--screen WxH] [--seconds N] [--inputs] [--inputs-at S] -- <command...>

Listens on a Unix socket, starts the command with PAINTEDWALL_EMBED_SOCKET set, prints every message
winemac sends ("<-") and what it sends back ("->"). It answers hello with the screen size, hosts the
first window (the next one if it goes away) that reports a context with DIR/host (a CALayerHost), checks that the hosted picture
changes (DIR/avg on three captures of the host window only, 3 s after it
appears and again 8 s before the end), and with --inputs sends focus, the
keys a and b, a left click at (50,60), a wheel click down, then a screen change to 1600x900 and a right
click at (10,10). The command's own output is printed at
the end. DIR is where host and avg from tests/embed were built. EMBED_KEEP=1 keeps the captures in the
work directory.
"""
import argparse, json, os, select, socket, subprocess, sys, tempfile, time

ap = argparse.ArgumentParser()
ap.add_argument("--tools", default=os.environ.get("EMBED_TOOLS", "."))
ap.add_argument("--screen", default="1280x720")
ap.add_argument("--seconds", type=float, default=25)
ap.add_argument("--inputs", action="store_true")
ap.add_argument("--inputs-at", type=float, default=3, help="seconds after the window is hosted")
ap.add_argument("cmd", nargs=argparse.REMAINDER)
a = ap.parse_args()
cmd = a.cmd[1:] if a.cmd and a.cmd[0] == "--" else a.cmd
sw, sh = (int(v) for v in a.screen.split("x"))

work = tempfile.mkdtemp(prefix="emb", dir=os.environ.get("EMBED_WORK"))
path = os.path.join(work, "s")
srv = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
srv.bind(path)
os.chmod(path, 0o600)
srv.listen(4)
out = open(path + ".out", "w")
game = subprocess.Popen(cmd, env=dict(os.environ, PAINTEDWALL_EMBED_SOCKET=path), stdout=out, stderr=subprocess.STDOUT)
print(f"socket {path}, game pid {game.pid}", flush=True)

conns, bufs = [], {}
host = hosted = hosted_size = inputs_at = late_at = None
hosted_gone = False
start = time.time()


def send(c, msg):
    print("->", json.dumps(msg), flush=True)
    c.sendall((json.dumps(msg) + "\n").encode())


pids = []


def check_game_windows():
    winid = os.path.join(a.tools, "winid")
    if not os.path.exists(winid):
        return
    for pid in pids:
        r = subprocess.run([winid, str(pid)], capture_output=True, text=True)
        for line in r.stdout.splitlines():
            print(f"game window pid {pid}: {line}", flush=True)


def check_host():
    check_game_windows()
    wid = None
    for _ in range(40):
        try:
            for line in open(os.path.join(work, "host.out")):
                if " window " in line:
                    wid = line.split(" window ")[1].split()[0]
        except FileNotFoundError:
            pass
        if wid:
            break
        time.sleep(0.1)
    if not wid:
        print("host window not found", flush=True)
        return
    for i in range(3):
        png = os.path.join(work, f"cap{i}.png")
        subprocess.run(["screencapture", "-x", "-o", f"-l{wid}", png])
        r = subprocess.run([os.path.join(a.tools, "avg"), png], capture_output=True, text=True)
        print("hosted picture", r.stdout.strip(), flush=True)
        if os.environ.get("EMBED_KEEP"):
            os.replace(png, os.path.join(work, f"hosted{int(time.time() - start)}-{i}.png"))
        else:
            os.unlink(png)
        time.sleep(0.7)


def do_inputs(c, window):
    send(c, {"focus": True})
    time.sleep(0.3)
    for code, ch in ((0, "a"), (11, "b")):
        send(c, {"key": {"down": True, "keycode": code, "chars": ch, "modifiers": 0, "repeat": False}})
        send(c, {"key": {"down": False, "keycode": code, "chars": ch, "modifiers": 0, "repeat": False}})
    send(c, {"mouse": {"window": window, "x": 50, "y": 60, "buttons": 0}})
    send(c, {"mouse": {"window": window, "x": 50, "y": 60, "buttons": 1}})
    send(c, {"mouse": {"window": window, "x": 50, "y": 60, "buttons": 0}})
    send(c, {"scroll": {"window": window, "dx": 0, "dy": -1, "precise": False}})
    time.sleep(0.5)
    send(c, {"screen": {"width": 1600, "height": 900, "scale": 2}})
    time.sleep(0.5)
    send(c, {"mouse": {"window": window, "x": 10, "y": 10, "buttons": 2}})
    send(c, {"mouse": {"window": window, "x": 10, "y": 10, "buttons": 0}})


try:
    while time.time() - start < a.seconds and game.poll() is None:
        r, _, _ = select.select([srv] + conns, [], [], 0.2)
        for s in r:
            if s is srv:
                c, _ = srv.accept()
                conns.append(c)
                bufs[c] = b""
                continue
            data = s.recv(65536)
            if not data:
                conns.remove(s)
                continue
            bufs[s] += data
            while b"\n" in bufs[s]:
                line, bufs[s] = bufs[s].split(b"\n", 1)
                print("<-", line.decode(), flush=True)
                msg = json.loads(line)
                if "hello" in msg:
                    pids.append(msg.get("pid"))
                    send(s, {"screen": {"width": sw, "height": sh, "scale": 2}})
                elif msg.get("gone") and hosted and hosted[1] == msg["window"]:
                    hosted_gone = True
                elif msg.get("context") and (hosted is None or hosted_gone or (hosted[1] == msg["window"] and
                                                               hosted_size != (msg["width"], msg["height"]))):
                    hosted_gone = False
                    if host and host.poll() is None:
                        host.terminate()
                        host.wait()
                    first = hosted is None
                    hosted = (s, msg["window"])
                    hosted_size = (msg["width"], msg["height"])
                    env = dict(os.environ, HOST_FIT=f'{msg["width"]}x{msg["height"]}')
                    host = subprocess.Popen([os.path.join(a.tools, "host"), str(msg["context"]),
                                             str(int(a.seconds - (time.time() - start)) + 1)], env=env,
                                            stdout=open(os.path.join(work, "host.out"), "w"), stderr=subprocess.STDOUT)
                    if not first:
                        continue
                    inputs_at = time.time() + a.inputs_at
                    late_at = start + a.seconds - 8 if a.seconds >= 20 else None
        if inputs_at and time.time() >= inputs_at:
            inputs_at = None
            check_host()
            if a.inputs:
                do_inputs(*hosted)
        if late_at and time.time() >= late_at:
            late_at = None
            print("late check:", flush=True)
            check_host()
finally:
    time.sleep(1)
    for p in (host, game):
        if p and p.poll() is None:
            p.terminate()
    out.close()
    print("game output:", flush=True)
    sys.stdout.write(open(path + ".out").read())
