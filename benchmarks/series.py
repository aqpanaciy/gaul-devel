"""Freeze and run a serial Benchmark Suite matrix in a fresh directory."""
import argparse
from itertools import product
import json
from pathlib import Path
import random
import subprocess
import sys
import time

from run import MATRIX, digest, file_hash, write_json

CLI = Path(__file__).with_name("run.py")
PILOT = dict(budget=100000, sizes="all", seeds=list(range(185200, 185210)))


def plan(profile):
    matrix = json.loads(MATRIX.read_bytes())
    spec = PILOT if profile == "pilot" else matrix["profiles"][profile]
    cells = []
    for task, info in matrix["tasks"].items():
        sizes = info["sizes"]
        sizes = {"minimum": sizes[:1], "extremes": sorted({min(sizes), max(sizes)}),
                 "all": sizes}[spec["sizes"]]
        methods = {"binary": ["ga"], "real": ["ga", "de", "pso"],
                   "zdt": ["best_set", "pareto_set", "nsga2"]}[info["group"]]
        for n, method in product(sizes, methods):
            cells.append([task, n, method])
    return dict(schema="gaul-series-v1", profile=profile, budget=spec["budget"],
                cells=cells, seeds=spec["seeds"], order_seed=185301,
                seed_sha256=digest("".join(f"{s}\n" for s in spec["seeds"]).encode()),
                matrix_sha256=file_hash(MATRIX))


def schedule(grid):
    rng = random.Random(grid["order_seed"])
    for seed in grid["seeds"]:
        cells = grid["cells"].copy()
        rng.shuffle(cells)
        for task, n, method in cells:
            yield task, n, method, seed


def name(key):
    return "-".join(map(str, key))


def trial(worker, key, budget, folder):
    task, n, method, seed = key
    options = (["moga", "--survival", method] if task.startswith("zdt") else [method])
    return subprocess.run([sys.executable, "-B", str(CLI), "--worker", str(worker),
                           "--task", task, "--dimension", str(n), "--algorithm", *options,
                           "--seed", str(seed), "--budget", str(budget), "--out", str(folder)])


def execute(worker, out, profile):
    grid = plan(profile)
    out.mkdir(parents=True, exist_ok=False)
    write_json(out/"plan.json", grid)
    with (out/"elapsed.csv").open("x", encoding="ascii", newline="") as log:
        log.write("trial,seconds,exit\n")
        for index, key in enumerate(schedule(grid), 1):
            folder = out/name(key)
            start = time.perf_counter()
            result = trial(worker, key, grid["budget"], folder)
            elapsed = time.perf_counter() - start
            if result.returncode not in (0, 1) or not (folder/"SHA256SUMS").is_file():
                raise RuntimeError(folder)
            log.write(f"{folder.name},{elapsed:.17g},{result.returncode}\n")
            log.flush()
            if index % len(grid["cells"]) == 0:
                print(key[-1], index, flush=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("worker", type=Path)
    parser.add_argument("out", type=Path)
    parser.add_argument("--profile", choices=["pilot", "smoke", "regression", "research"],
                        default="smoke")
    args = parser.parse_args()
    execute(args.worker.resolve(strict=True), args.out, args.profile)
