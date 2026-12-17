"""Compare fixed, alternating and feedback-driven local solvers in PSO."""
import argparse
from concurrent.futures import ThreadPoolExecutor
from itertools import product
from pathlib import Path
import subprocess

from boundaries import BUDGETS, PROFILES
from compare import require
from extended import FUNCTIONS, save
from local_search import BLOCKS, FIELDS

DIMS = (10, 20, 40)
SEEDS = range(60, 80)
METHODS = ("simplex", "hill", "alternate-s", "alternate-h", "feedback-s", "feedback-h")


def cases():
    return product(FUNCTIONS, DIMS, SEEDS, BLOCKS, METHODS)


def run(exe, case):
    f, d, seed, block, method = case
    args = [exe, "pso", f, str(d), str(seed), "--long", *map(str, PROFILES["selected"]),
            "reflect", "restart", "global", "collapse", method, str(block)]
    lines = subprocess.check_output(args, timeout=120, text=True).splitlines()
    require(len(lines) == len(BUDGETS), "missing checkpoint")
    rows = []
    for n, line in zip(BUDGETS, lines):
        fields = line.split(",")
        trace = fields.pop(0).strip() if "-" in method else ""
        require(len(fields) == len(FIELDS), "output format")
        row = dict(function=f, dim=d, seed=seed, block=block, method=method, trace=trace,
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
            if len(results) % 540 == 0:
                print(len(results), flush=True)
    save(args.out / "runs.csv.gz", results)
