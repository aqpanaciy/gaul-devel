"""Fixed-work population scaling. Run this serially before offline analysis."""
import argparse
from itertools import product
import json
import math
import os
from pathlib import Path
import platform
import random
from statistics import median
import subprocess
import sys

from pilot import table
from timed import TASKS, CASES, digest

SIZES = (100, 250, 500, 1000)
SEEDS = range(185620, 185626)
BUDGET = 100000


def measure(worker, task, seed, size, mode, algorithm, cost, budget=BUDGET):
    command = [str(worker), "30", str(budget), str(seed), "builtin",
               "scale_"+algorithm, task, mode, str(size), str(cost)]
    data = subprocess.check_output(command, env=dict(os.environ, OMP_NUM_THREADS="1",
                                                     OMP_THREAD_LIMIT="1"), timeout=90)
    values = memoryview(data).cast("d")
    stride = 4*size+4
    if len(values) != 1+budget//size*stride or not 0 < values[0] <= 2**30:
        raise ValueError(f"invalid trace size or memory {command}")
    elapsed, selection, first, mutants = (list(values[1+4*size+j::stride]) for j in range(4))
    phase = (1 if seed%2 else -1) if size == 250 else 0
    for g, (t, s, f, m) in enumerate(zip(elapsed, selection, first, mutants)):
        if (not math.isfinite(t) or not 0 <= s <= t or not 1 <= f <= (2 if g else 1)*size or
                m != g*size//10 + (phase if g%2 else 0) or
                (g and (t < elapsed[g-1] or s < selection[g-1]))):
            raise ValueError(f"invalid generation {g} in {command}")
    raw = b"".join(data[i:i+32*size] for i in range(8, len(data), 8*stride))
    row = dict(task=task, seed=seed, size=size, mode=mode, algorithm=algorithm, cost=cost,
               calls=budget, generations=len(first)-1, mutants=int(mutants[-1]),
               seconds=elapsed[-1], selection_s=selection[-1], peak_bytes=int(values[0]),
               median_front=median(first[1:]), max_front=max(first[1:]),
               overflow=sum(f > size for f in first[1:])/(len(first)-1),
               initial_sha256=digest(raw[:size*16]), trajectory_sha256=digest(raw))
    return row, raw, first


def study(worker, out):
    out.mkdir(parents=True, exist_ok=False)
    grid = []
    rng = random.Random(185303)
    for task, seed in product(TASKS, SEEDS):
        sizes = list(SIZES)
        rng.shuffle(sizes)
        for size in sizes:
            cases = list(product(CASES, (0, 256) if task == "zdt3" else (0,)))
            rng.shuffle(cases)
            grid.extend((task, seed, size, mode, alg, cost) for (mode, alg), cost in cases)
    revision, compiler, build, flags, library = Path(str(worker)+".build").read_text().splitlines()
    manifest = dict(source=revision, compiler=compiler, flags=flags.strip(), build=build,
                    worker_sha256=digest(worker.read_bytes()), library_sha256=digest(Path(library).read_bytes()),
                    script_sha256=digest(Path(__file__).read_bytes()), python=platform.python_version(),
                    platform=platform.platform(), byteorder=sys.byteorder, budget=BUDGET,
                    affinity=sorted(os.sched_getaffinity(0)) if hasattr(os, "sched_getaffinity") else None,
                    seed_sha256=digest("".join(f"{i}\n" for i in SEEDS).encode()),
                    warmup_seed=185199, order_seed=185303, grid=grid)
    (out / "manifest.json").write_bytes((json.dumps(manifest, indent=2)+"\n").encode())
    for mode, alg in CASES:
        measure(worker, "zdt3", 185199, 100, mode, alg, 0, 10000)
    initial, seen, growth, rows = {}, {}, [], []
    for item in grid:
        task, seed, size, mode, alg, cost = item
        row, raw, first = measure(worker, *item)
        # Compare the shared initial prefix across population sizes too.
        for n in SIZES:
            if n <= size:
                sha = digest(raw[:n*16])
                if initial.setdefault((task, seed, n), sha) != sha:
                    raise ValueError(f"unpaired prefix {item}")
        key = (task, seed, size, mode)
        check = row["trajectory_sha256"], first
        if key not in seen:
            seen[key] = check
            (out / f"{task}-{seed}-{size}-{mode}.bin").write_bytes(raw)
            growth.append(dict(task=task, seed=seed, size=size, mode=mode,
                               first_front=" ".join(str(int(x)) for x in first)))
        elif seen[key] != check:
            raise ValueError(f"changed trajectory {item}")
        rows.append(row)
        if len(rows) % 28 == 0:
            print(task, seed, len(rows), flush=True)
    table(out/"growth.csv", growth)
    table(out/"timing.csv", rows)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("worker", type=Path)
    parser.add_argument("out", type=Path)
    args = parser.parse_args()
    study(args.worker.resolve(), args.out)
