"""Compare equal-cost local search blocks in the selected PSO profile."""
import argparse
from concurrent.futures import ThreadPoolExecutor
from itertools import product
from pathlib import Path
import subprocess

from boundaries import BUDGETS, PROFILES
from compare import require
from extended import FUNCTIONS, save
from hybrid import COLUMNS

METHODS = ("coordinate", "simplex", "hill")
BLOCKS = (400, 2000)
FIELDS = ["skipped", "improved_blocks", "local_hits"] + COLUMNS


def cases():
    return product(FUNCTIONS, (10, 20), range(10, 60), BLOCKS, METHODS)


def run(exe, case):
    f, d, seed, block, method = case
    args = [exe, "pso", f, str(d), str(seed), "--long", *map(str, PROFILES["selected"]),
            "reflect", "restart", "global", "collapse", method, str(block)]
    lines = subprocess.check_output(args, timeout=120, text=True).splitlines()
    require(len(lines) == len(BUDGETS), "missing checkpoint")
    rows = []
    for n, line in zip(BUDGETS, lines):
        fields = line.split(",")
        require(len(fields) == len(FIELDS), "output format")
        row = dict(function=f, dim=d, seed=seed, block=block, method=method,
                   **dict(zip(FIELDS, fields)))
        require(int(row["evaluations"]) == n and int(row["probes"]) == n//5, "budget")
        rows.append(row)
    return rows


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("exe")
    parser.add_argument("out", type=Path)
    parser.add_argument("--jobs", type=int, default=1)
    args = parser.parse_args()
    args.out.mkdir()
    results = []
    with ThreadPoolExecutor(args.jobs) as pool:
        for batch in pool.map(lambda case: run(args.exe, case), cases()):
            results.extend(batch)
            if len(results) % 450 == 0:
                print(len(results), flush=True)
    save(args.out / "runs.csv.gz", results)
