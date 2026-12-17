"""Paired trials on six functions, with separate repeats for elapsed time."""
import argparse
from itertools import product
from pathlib import Path
from random import Random

from extended import save
from race import DIMS, METHODS, REPEATS, run

FUNCTIONS = ("rosenbrock", "rastrigin", "shifted", "ackley", "griewank", "schwefel")
SEEDS = range(140, 152)
LANES = range(6)


def schedule(lane):
    rng = Random(18520 + lane)
    for rep in REPEATS:
        cases = list(product(FUNCTIONS, DIMS, SEEDS[lane::len(LANES)]))
        rng.shuffle(cases)
        for f, d, seed in cases:
            methods = list(METHODS)
            rng.shuffle(methods)
            for m in methods:
                yield rep, f, d, seed, m


def measure(exe, out, lane):
    for method in METHODS:
        run(exe, "", 20, 139, method, "ackley", True)
    rows = []
    for index, (rep, f, d, seed, m) in enumerate(schedule(lane), 1):
        try:
            batch = run(exe, "", d, seed, m, f, rep > 0)
        except Exception:
            print("failed", lane, rep, f, d, seed, m, flush=True)
            raise
        for row in batch:
            rows.append(dict(rep=rep, function=f, dim=d, seed=seed, method=m, **row))
        if index % 12 == 0:
            print(index, flush=True)
    save(out / f"lane{lane}.csv.gz", rows)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("exe")
    parser.add_argument("out", type=Path)
    parser.add_argument("lane", type=int, choices=LANES)
    args = parser.parse_args()
    args.out.mkdir(exist_ok=True)
    measure(args.exe, args.out, args.lane)
