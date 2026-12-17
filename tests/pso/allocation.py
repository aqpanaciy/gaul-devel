"""Select Simplex block lengths and compare feedback on distinct seeds."""
import argparse
from concurrent.futures import ThreadPoolExecutor
from itertools import product
from pathlib import Path
from statistics import mean
import subprocess

from boundaries import PROFILES
from compare import require
from extended import FUNCTIONS, read, save
from local_search import FIELDS

DIMS = (5, 10, 20, 40)
BLOCKS = (400, 1000, 2000, 4000, 8000, 20000)
SCREEN = range(30, 40)
TEST = range(60, 80)


def cases(chosen=None, controls=False):
    for d in DIMS:
        variants = [(b, "fixed") for b in BLOCKS]
        if chosen:
            variants.extend([(0, "fixed"), (chosen[d], "feedback")])
        if controls:
            variants = [(chosen[d], policy) for policy in ("ten", "half")]
        yield from product(FUNCTIONS, [d], TEST if chosen else SCREEN, variants)


def run(exe, case):
    f, d, seed, (block, policy) = case
    method = "simplex" if block else "none"
    args = [exe, "pso", f, str(d), str(seed), "--long", *map(str, PROFILES["selected"]),
            "reflect", "restart", "global", "collapse", method, str(block), policy]
    line = subprocess.check_output(args, timeout=120, text=True).strip()
    trace, *fields = line.split(",")
    require(len(fields) == len(FIELDS), "output format")
    row = dict(function=f, dim=d, seed=seed, block=block, policy=policy,
               **dict(zip(FIELDS, fields)), trace=trace.strip())
    require(int(row["evaluations"]) == 200000, "total budget")
    if policy != "feedback":
        expected = {"ten": 20000, "fixed": 40000, "half": 100000}[policy]
        require(int(row["probes"]) == (expected if block else 0), "fixed budget")
    return row


def rank_table(rows):
    errors = {(r["function"], int(r["dim"]), int(r["seed"]), int(r["block"])):
              float(r["error"]) for r in rows}
    require(len(errors) == len(rows) == len(list(cases())), "screen coverage")
    ranks = {(d, b): [] for d, b in product(DIMS, BLOCKS)}
    for f, d, seed in product(FUNCTIONS, DIMS, SCREEN):
        values = [errors[f, d, seed, b] for b in BLOCKS]
        for b, x in zip(BLOCKS, values):
            ranks[d, b].append(1 + sum(y < x for y in values) + (values.count(x)-1)/2)
    return {k: mean(v) for k, v in ranks.items()}


def select(rows):
    ranks = rank_table(rows)
    return {d: min(BLOCKS, key=lambda b: ranks[d, b]) for d in DIMS}


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("exe")
    parser.add_argument("out", type=Path)
    parser.add_argument("--jobs", type=int, default=1)
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--holdout", action="store_true")
    mode.add_argument("--controls", action="store_true")
    args = parser.parse_args()
    chosen = None
    if args.holdout or args.controls:
        chosen = select(read(args.out / "screen.csv.gz"))
    else:
        args.out.mkdir()
    results = []
    with ThreadPoolExecutor(args.jobs) as pool:
        for row in pool.map(lambda case: run(args.exe, case), cases(chosen, args.controls)):
            results.append(row)
            if len(results) % 120 == 0:
                print(len(results), flush=True)
    name = "controls" if args.controls else "holdout" if chosen else "screen"
    save(args.out / (name + ".csv.gz"), results)
    print(chosen or select(results), flush=True)
