"""Measure serial ZDT evolution and retain deterministic objective traces."""
import argparse
from bisect import bisect_right
import hashlib
from itertools import product
import json
import math
import os
from pathlib import Path
import platform
import random
import subprocess
import sys

from pilot import table
from hybrid import TASKS, FAMILIES, name

MODES = tuple(name(f, 100) for f in FAMILIES)
CASES = [(mode, alg) for mode in MODES for alg in ("scan", "heap")
         if mode != "nsga2" or alg == "scan"]
SEEDS = range(185610, 185620)
LIMITS = (20, 150)
FRAME = 400 * 8


def digest(data):
    return hashlib.sha256(data).hexdigest()


def measure(worker, task, seed, mode, algorithm):
    command = [str(worker), "30", "500000", str(seed), "builtin",
               "clock_"+algorithm, task, mode]
    data = subprocess.check_output(command, env=dict(os.environ, OMP_NUM_THREADS="1",
                                                     OMP_THREAD_LIMIT="1"), timeout=60)
    values = memoryview(data).cast("d")
    rss = values[0]
    elapsed = list(values[401::402])
    selection = list(values[402::402])
    if (len(values) != 1+402*len(elapsed) or len(elapsed) < 1000 or
            not 0 < rss <= 2**30 or elapsed[-1] <= .150 or
            any(not math.isfinite(t) or not 0 <= s <= t for t, s in zip(elapsed, selection)) or
            any(b < a for a, b in zip(elapsed, elapsed[1:]))):
        raise ValueError(f"invalid timed trace {command}")
    trace = b"".join(data[i:i+FRAME] for i in range(8, len(data), FRAME+16))
    result = dict(task=task, seed=seed, mode=mode, algorithm=algorithm,
                  fixed_s=elapsed[999], selection_s=selection[999], peak_bytes=int(rss),
                  initial_sha256=digest(trace[:FRAME//2]), fixed_sha256=digest(trace[:1000*FRAME]))
    for ms in LIMITS:
        count = bisect_right(elapsed, ms/1000)
        if not 0 < count < len(elapsed):
            raise ValueError(f"deadline not bracketed {command}")
        result[f"calls_{ms}"] = count*100
        result[f"elapsed_{ms}"] = elapsed[count-1]
        result[f"next_{ms}"] = elapsed[count]
    return result, trace


def study(worker, out):
    out.mkdir(parents=True, exist_ok=False)
    grid = []
    rng = random.Random(185302)
    for task, seed in product(TASKS, SEEDS):
        for repeat in range(3):
            order = CASES.copy()
            rng.shuffle(order)
            grid.extend((task, seed, mode, alg, repeat) for mode, alg in order)
    revision, compiler, build, flags, library = Path(str(worker)+".build").read_text().splitlines()
    manifest = dict(source=revision, compiler=compiler, flags=flags.strip(), build=build,
                    worker_sha256=digest(worker.read_bytes()), library_sha256=digest(Path(library).read_bytes()),
                    script_sha256=digest(Path(__file__).read_bytes()), python=platform.python_version(),
                    platform=platform.platform(), byteorder=sys.byteorder, limits_ms=LIMITS,
                    affinity=sorted(os.sched_getaffinity(0)) if hasattr(os, "sched_getaffinity") else None,
                    seed_sha256=digest("".join(f"{i}\n" for i in SEEDS).encode()),
                    warmup_seed=185199, order_seed=185302, grid=grid)
    (out / "manifest.json").write_bytes((json.dumps(manifest, indent=2)+"\n").encode())
    for mode, alg in CASES:
        measure(worker, "zdt1", 185199, mode, alg)
    initial, rows, traces = {}, [], {}
    for task, seed, mode, alg, repeat in grid:
        row, trace = measure(worker, task, seed, mode, alg)
        # The digest covers objective pairs. Different tasks map the same
        # initial genomes to different second objectives.
        if initial.setdefault((task, seed), row["initial_sha256"]) != row["initial_sha256"]:
            raise ValueError("unpaired initialization")
        path = out / f"{task}-{seed}-{mode}.bin"
        if path in traces:
            shared = min(len(trace), len(traces[path]))
            if traces[path][:shared] != trace[:shared]:
                raise ValueError(f"changed trajectory {path}")
        if path not in traces or len(trace) > len(traces[path]):
            traces[path] = trace
        rows.append(dict(row, repeat=repeat))
        if len(rows) % (3*len(CASES)) == 0:
            for dest, raw in traces.items():
                dest.write_bytes(raw)
            traces.clear()
            print(task, seed, len(rows), flush=True)
    table(out / "timing.csv", rows)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("worker", type=Path)
    parser.add_argument("out", type=Path)
    args = parser.parse_args()
    study(args.worker.resolve(), args.out)
