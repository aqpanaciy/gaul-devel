"""Factorial study of budget feedback, solver choice and Simplex reuse."""
import argparse
from concurrent.futures import ThreadPoolExecutor
from itertools import product
from pathlib import Path
import subprocess

from boundaries import PROFILES
from compare import require
from extended import FUNCTIONS, save
from switching import BLOCKS, DIMS, SEEDS, FIELDS

FACTORS = (("fixed", "feedback"), ("alternate-h", "feedback-h"), ("fresh", "rebase"))
FULL = ("feedback", "feedback-h", "rebase")
REVERSED = ("feedback", "feedback-s", "rebase")
VARIANTS = list(product(*FACTORS)) + [REVERSED]


def cases():
    return product(DIMS, FUNCTIONS, SEEDS, BLOCKS, VARIANTS)


def checkpoints(exe, case, *, million=False, shape=None):
    d, f, seed, block, (budget, method, state) = case
    args = [exe, "pso", f, str(d), str(seed), "--long", *map(str, PROFILES["selected"]),
            "reflect", "restart", "global", "collapse", method, str(block), budget, state]
    if million:
        args.append("--million")
    columns = FIELDS
    if shape:
        args.append(shape)
        columns = ["attempts", "accepted", "sigma", "effective_rank", "off_diagonal"] + FIELDS
    lines = subprocess.check_output(args, timeout=120, text=True).splitlines()
    targets = (200000, 500000, 1000000) if million else (200000,)
    require(len(lines) == len(targets), "checkpoint count")
    rows = []
    for line, target in zip(lines, targets):
        trace, *fields = line.split(",")
        require(len(fields) == len(columns), "output format")
        row = dict(function=f, dim=d, seed=seed, block=block, budget=budget, method=method,
                   state=state, trace=trace.strip(), **dict(zip(columns, fields)))
        if shape:
            row["shape"] = shape
        require(int(row["evaluations"]) == target, "total budget")
        rows.append(row)
    return rows


def run(exe, case):
    return checkpoints(exe, case)[0]


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("exe")
    parser.add_argument("out", type=Path)
    parser.add_argument("--jobs", type=int, default=1)
    args = parser.parse_args()
    args.out.mkdir()
    results = []
    with ThreadPoolExecutor(args.jobs) as pool:
        for row in pool.map(lambda case: run(args.exe, case), cases()):
            results.append(row)
            if len(results) % 180 == 0:
                print(len(results), flush=True)
    save(args.out / "runs.csv.gz", results)
