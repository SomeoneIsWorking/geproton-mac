"""Say how much of a running program's ordered memory access goes to memory only one thread uses.

Reads the file FEX writes with FEX_MEMORYPROFILE=<path prefix> (layout: MemoryProfile.h in the FEX fork) twice,
some seconds apart, and sorts the accesses in between by who else used the same 64 KB:
  one thread, always    no other thread touched it since the program started
  one thread, for now   others touched it earlier, only one did in the window
  read by several       several threads, nobody stored to it in the window
  passed around         several threads, 1000 or more accesses for each change of thread
  shared                several threads, fewer than that
Addresses 64 GB apart are counted together, which can only make memory look more shared. Accesses FEX leaves
unordered (through the stack pointer, vectors) and those of native code aren't in the file.

Usage: uv run --with numpy tests/arm64/memory_profile.py <file> [--seconds 10]
"""
import argparse
import time

import numpy as np

SLOTS = 1 << 20
THREADS = 127


def snapshot(path):
    owners = np.fromfile(path, np.uint32, SLOTS * 2).reshape(SLOTS, 2)
    counts = []
    for t in range(THREADS):
        c = np.fromfile(path, np.uint64, SLOTS * 2, offset=(8 << 20) + t * (16 << 20)).reshape(SLOTS, 2)
        if not c.any():
            if t > 60:
                break
            c = None
        counts.append(c)
    return owners[:, 1].astype(np.int64), counts


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("file")
    p.add_argument("--seconds", type=float, default=10)
    a = p.parse_args()
    changes0, before = snapshot(a.file)
    start = time.time()
    time.sleep(a.seconds)
    changes1, after = snapshot(a.file)
    took = time.time() - start

    loads, stores, users, ever = (np.zeros(SLOTS, np.int64) for _ in range(4))
    threads = []
    for t, c in enumerate(after):
        if c is None:
            continue
        old = before[t] if t < len(before) and before[t] is not None else 0
        d = (c - old).astype(np.int64)
        n = d.sum(axis=1)
        loads += d[:, 0]
        stores += d[:, 1]
        users += n > 0
        ever += c.any(axis=1)
        threads.append((int(n.sum()), t + 1, int((n > 0).sum())))
    total = loads + stores
    changes = changes1 - changes0
    several = users > 1
    passed = several & (stores > 0) & (total >= 1000 * np.maximum(changes, 1))
    kinds = {
        "one thread, always": (users == 1) & (ever == 1),
        "one thread, for now": (users == 1) & (ever > 1),
        "read by several": several & (stores == 0),
        "passed around": passed,
        "shared": several & (stores > 0) & ~passed,
    }
    print(f"{total.sum() / took / 1e6:.0f} million ordered accesses a second, {100 * stores.sum() / total.sum():.0f} % stores")
    print(f"{'':22}{'accesses':>9}{'loads':>8}{'stores':>8}{'64 KB blocks':>14}{'changes/s':>11}")
    for name, m in kinds.items():
        print(f"{name:22}{100 * total[m].sum() / total.sum():8.1f}%{100 * loads[m].sum() / loads.sum():7.1f}%"
              f"{100 * stores[m].sum() / stores.sum():7.1f}%{int(m.sum()):14}{changes[m].sum() / took:11.0f}")
    print("busiest threads: " + ", ".join(f"{t}: {100 * n / total.sum():.0f} % in {b} blocks" for n, t, b in sorted(threads)[:-7:-1]))


if __name__ == "__main__":
    main()
