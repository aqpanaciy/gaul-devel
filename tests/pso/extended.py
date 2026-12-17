"""Factorial PSO screen and held-out comparisons with two GAUL DE strategies."""
import argparse
import csv
import gzip
from itertools import product
from pathlib import Path
from statistics import mean
import subprocess

from compare import FIELDS, require, write

FUNCTIONS = ("sphere", "rosenbrock", "rastrigin", "ackley", "ellipsoid", "shifted")
PAIRS = ((1, 1), (1.49618, 1.49618), (2, 2), (2, 1), (1, 2))
GRID = [(size, a, b, cap) for size, (a, b), cap in product((20, 40, 80), PAIRS, (0.5, 2, 5, 0))]
BASE = (40, 1.49618, 1.49618, 2)
TIMED = "ms evaluations error first_hit last_us elapsed_us point".split()


def solve(exe, method, config, f, d, seed, timed=False):
    mode = "--time" if timed else "--fixed"
    engine = "pso" if method == "selected" else method
    raw = subprocess.check_output([exe, engine, f, str(d), str(seed), mode, *map(str, config)],
                                  text=True, timeout=30)
    fields = TIMED if timed else FIELDS
    lines = raw.strip().splitlines()
    require(len(lines) == (3 if timed else 1), "output length")
    for line in lines:
        values = line.split(",")
        require(len(fields) == len(values), "output fields")
        row = dict(function=f, dim=d, seed=seed, method=method, config=GRID.index(config),
                   **dict(zip(fields, values)))
        yield row


def ranks(rows):
    groups = {}
    for r in rows:
        key = r["function"], int(r["seed"])
        i = int(r["config"])
        group = groups.setdefault(key, {})
        require(i not in group and int(r["dim"]) == 10 and r["method"] == "pso", "grid")
        group[i] = float(r["error"])
    require(set(groups) == set(product(FUNCTIONS, range(10))), "missing screen case")
    scores = [[] for _ in GRID]
    for group in groups.values():
        require(set(group) == set(range(len(GRID))), "incomplete grid")
        for i, v in group.items():
            scores[i].append(1 + sum(x < v for x in group.values())
                             + (sum(x == v for x in group.values()) - 1) / 2)
    return [dict(config=i, size=n, c1=a, c2=b, cap=cap, mean_rank=mean(scores[i]))
            for i, (n, a, b, cap) in enumerate(GRID)]


def save(path, rows):
    with gzip.open(path, "xt", encoding="ascii", newline="") as stream:
        writer = csv.DictWriter(stream, fieldnames=list(rows[0]), lineterminator="\n")
        writer.writeheader()
        writer.writerows(rows)


def screen(exe, out):
    out.mkdir()
    rows = []
    for f in FUNCTIONS:
        for seed, config in product(range(10), GRID):
            rows.extend(solve(exe, "pso", config, f, 10, seed))
        print(f, len(rows), flush=True)
    save(out / "screen.csv.gz", rows)
    table = ranks(rows)
    write(out / "ranks.csv", table)
    print("Selected", min(table, key=lambda x: x["mean_rank"]), flush=True)


def read(path):
    opener = gzip.open if path.suffix == ".gz" else open
    with opener(path, "rt", encoding="ascii") as stream:
        return list(csv.DictReader(stream))


def methods(table):
    selected = min(table, key=lambda x: float(x["mean_rank"]))
    return {"pso": BASE, "selected": GRID[int(selected["config"])],
            "de": BASE, "best": BASE}


def holdout(exe, out):
    configs = methods(ranks(read(out / "screen.csv.gz")))
    print(configs, flush=True)
    names = list(configs)
    for timed in (False, True):
        rows = []
        for rep in range(3 if timed else 1):
            for f, d in product(FUNCTIONS, (10, 20)):
                for seed in range(29 if timed else 30, 60):
                    offset = (seed + rep) % len(names)
                    for m in names[offset:] + names[:offset]:
                        for r in solve(exe, m, configs[m], f, d, seed, timed):
                            if seed != 29:
                                rows.append(dict(repeat=rep, **r))
                print("timed" if timed else "fixed", rep, f, d, len(rows), flush=True)
        save(out / ("timed.csv.gz" if timed else "fixed.csv.gz"), rows)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("exe")
    parser.add_argument("out", type=Path)
    parser.add_argument("--holdout", action="store_true")
    args = parser.parse_args()
    (holdout if args.holdout else screen)(args.exe, args.out)
