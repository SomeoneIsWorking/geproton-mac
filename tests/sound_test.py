#!/usr/bin/env -S python3 -I
"""Check that sound played by 32- and 64-bit Windows programs reaches the Mac's output device intact, in silence.

  sound_test.py --runner DIR [--api NAME ...] [--repeat N] [--priority N] [--load N] [--out DIR]

Builds tests/sound_play.c with mingw-w64 and runs it once for each way games play sound (waveOut, DirectSound,
XAudio2, XAudio2 refilled 256 frames at a time by a thread of its own, WASAPI). The runner's sound probe (WINECOREAUDIO_DUMP) writes what the device was handed to a WAV file in
OUT/<program> and has the device play silence; a runner without the probe is refused, since it would be heard.

A run passes when the file holds one unbroken two-second tone, 440 Hz left and 660 Hz right, at a quarter of full
scale: 10 ms at a time, the tone's level is within 3 %, what is left without it is under 1 % of it, and its phase never
moves, as it would at a gap, a repeat or a wrong speed. Silent gaps are listed with their place and length. The prefix and HOME are the run's own, under OUT.

--load keeps the Mac busy with that many processes that only compute, as other programs would, while the tones play.

Exits 0 if every run passed.
"""
import argparse, array, math, os, pathlib, shutil, struct, subprocess, sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import uncapped

HERE = pathlib.Path(__file__).resolve().parent
APIS = ("waveout", "dsound", "xaudio2", "stream", "wasapi")
TONES = (("left", 440), ("right", 660))
LEVEL, SECONDS = 0.25, 2.0


def read_wav(path):
    """The sample rate and each channel's samples as fractions of full scale."""
    raw = path.read_bytes()
    tag, channels, rate, _, _, bits = struct.unpack_from("<HHIIHH", raw, 20)
    kinds = {(3, 32): ("f", 1.0), (1, 16): ("h", 32768.0), (1, 32): ("i", 2147483648.0)}
    kind, scale = kinds[tag, bits]
    body = raw[44:]
    samples = array.array(kind, body[: len(body) - len(body) % (channels * bits // 8)])
    return rate, [[s / scale for s in samples[c::channels]] for c in range(channels)]


def fit(samples, first, count, step):
    """Level, phase and leftover (RMS, as a level) of the tone that turns STEP radians a sample."""
    ss = sc = cc = ys = yc = yy = 0.0
    for i in range(first, first + count):
        s, c, y = math.sin(step * i), math.cos(step * i), samples[i]
        ss += s * s; sc += s * c; cc += c * c; ys += y * s; yc += y * c; yy += y * y
    det = ss * cc - sc * sc
    a, b = (ys * cc - yc * sc) / det, (yc * ss - ys * sc) / det
    left = max(0.0, yy - a * ys - b * yc)
    return math.hypot(a, b), math.atan2(b, a), math.sqrt(2 * left / count)


def judge(samples, rate, hertz):
    """What is wrong with the tone in SAMPLES, and a line of its measurements."""
    loud = [i for i, y in enumerate(samples) if abs(y) > LEVEL / 100]
    if not loud:
        return ["silent"], "silent"
    begin, end = loud[0], loud[-1] + 1
    count, step = rate // 100, 2 * math.pi * hertz / rate
    # the ends are left out: converting the sample rate rounds them off
    fits = [fit(samples, i, count, step) for i in range(begin + count, end - 2 * count, count)]
    if not fits:
        return ["too short to measure"], f"{(end - begin) / rate:.3f} s"
    levels = [f[0] for f in fits]
    left = max(f[2] for f in fits) / LEVEL
    turns = [math.remainder(f[1] - fits[0][1], 2 * math.pi) for f in fits]
    drift = max(map(abs, turns))
    wrong = []
    if abs((end - begin) / rate - SECONDS) > 0.03:
        wrong.append("length")
    if min(levels) < 0.97 * LEVEL or max(levels) > 1.03 * LEVEL:
        wrong.append("level")
    if left > 0.01:
        wrong.append("distortion")
    if drift > 0.05:
        wrong.append("phase")
    return wrong, (f"{(end - begin) / rate:.3f} s, level {min(levels):.4f} to {max(levels):.4f}, "
                   f"leftover {100 * left:.2f} %, phase moves {drift:.3f} rad")


def gaps(channels, rate):
    """(second, milliseconds) of each stretch where every channel is silent inside the sound."""
    loud = [i for i, frame in enumerate(zip(*channels)) if any(frame)]
    return [(a / rate, 1000 * (b - a - 1) / rate) for a, b in zip(loud, loud[1:]) if b - a > rate // 2000]


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--runner", required=True, type=pathlib.Path, help="the packaged runner to test")
    ap.add_argument("--api", choices=APIS, action="append", help="only this way of playing (repeatable; default all)")
    ap.add_argument("--repeat", type=int, default=1, help="play each this many times (default 1)")
    ap.add_argument("--priority", type=int, default=0, help="SetThreadPriority value of stream's thread (default 0)")
    ap.add_argument("--load", type=int, default=0, help="processes computing alongside (default 0)")
    ap.add_argument("--out", type=pathlib.Path, default=HERE.parent / "scratch/sound-test",
                    help="output folder, emptied first (default scratch/sound-test)")
    a = ap.parse_args()
    runner, out = a.runner.resolve(), a.out.resolve()
    drivers = list(runner.glob("lib/wine/*-unix/winecoreaudio.so"))
    if not drivers or not all(b"WINECOREAUDIO_DUMP" in d.read_bytes() for d in drivers):
        sys.exit(f"{runner} has no sound probe, so its sound would be heard")
    shutil.rmtree(out, ignore_errors=True)
    (out / "home").mkdir(parents=True)
    env = dict(os.environ, HOME=str(out / "home"), WINEPREFIX=str(out / "prefix"), WINEDEBUG="-all",
               WINEDLLOVERRIDES="mscoree,mshtml=;winemenubuilder.exe=")
    wine, server = runner / "bin/wine", runner / "bin/wineserver"
    runs = failed = 0
    load = []
    try:
        subprocess.run([wine, "wineboot", "-i"], env=env, check=True, capture_output=True, timeout=300)
        load = [subprocess.Popen([sys.executable, "-I", "-c", "while True: pass"]) for _ in range(a.load)]
        for target, bits in (("i686", 32), ("x86_64", 64)):
            if bits == 32 and not (runner / "lib/wine/i386-windows").is_dir():
                print("32-bit: skipped, the runner has no 32-bit side")
                continue
            exe = out / f"sound_play{bits}.exe"
            subprocess.run([f"{target}-w64-mingw32-gcc", "-O2", HERE / "sound_play.c", "-o", exe, "-lwinmm", "-ldsound",
                            "-lole32", "-lavrt", "-lm"], check=True)
            for api, turn in ((api, turn) for api in a.api or APIS for turn in range(1, a.repeat + 1)):
                name = f"{api}{bits}" + (f"-{turn}" if a.repeat > 1 else "")
                folder = out / name
                folder.mkdir()
                run = subprocess.run([wine, exe, api, str(a.priority)], env=dict(env, WINECOREAUDIO_DUMP=str(folder)), text=True,
                                     capture_output=True, timeout=60)
                (folder / "output.txt").write_text(run.stdout + run.stderr)
                wavs = [w for w in sorted(folder.glob("*.wav")) if w.stat().st_size > 44]
                wrong = [] if run.returncode == 0 else [f"exit {run.returncode}: {run.stdout.strip()}"]
                lines = [f"  {line}" for line in run.stdout.splitlines() if line.startswith("priority")]
                if len(wavs) != 1:
                    wrong.append(f"{len(wavs)} streams with sound, expected 1")
                for wav in wavs:
                    rate, channels = read_wav(wav)
                    holes = gaps(channels, rate)
                    if holes:
                        lines.append(f"  {len(holes)} gaps, {sum(ms for _, ms in holes):.0f} ms: " +
                                     ", ".join(f"{ms:.1f} ms at {at:.2f} s" for at, ms in holes[:8]))
                    for (side, hertz), samples in zip(TONES, channels):
                        bad, text = judge(samples, rate, hertz)
                        wrong += [f"{side} {b}" for b in bad]
                        lines.append(f"  {side} at {rate} Hz: {text}")
                runs += 1
                failed += bool(wrong)
                print(f"{name}: {'WRONG: ' + '; '.join(wrong) if wrong else 'ok'}", *lines, sep="\n", flush=True)
    finally:
        for p in load:
            p.kill()
        subprocess.run([server, "-k"], env=env, capture_output=True)
    print(f"{runs - failed} of {runs} passed")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(uncapped.run(main))
