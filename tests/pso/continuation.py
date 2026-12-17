"""Compare short, interrupted GAUL Simplex runs at a fixed 20% share."""
import argparse
from concurrent.futures import ThreadPoolExecutor
from itertools import product
from pathlib import Path
import subprocess

from allocation import TEST
from boundaries import BUDGETS, PROFILES
from compare import require
from extended import FUNCTIONS, save
from local_search import FIELDS

DIMS = (20, 40)
BLOCKS = (50, 100, 200, 400)
MODES = ("fresh", "resume", "rebase")
COLUMNS = ["starts", "overtakes"] + FIELDS


def cases():
    return product(DIMS, FUNCTIONS, TEST, BLOCKS, MODES)


def run(exe, case):
    d, f, seed, block, mode = case
    args = [exe, "pso", f, str(d), str(seed), "--long", *map(str, PROFILES["selected"]),
            "reflect", "restart", "global", "collapse", "simplex", str(block), mode]
    lines = subprocess.check_output(args, timeout=120, text=True).splitlines()
    require(len(lines) == len(BUDGETS), "missing checkpoint")
    rows = []
    for n, line in zip(BUDGETS, lines):
        fields = line.split(",")
        require(len(fields) == len(COLUMNS), "fields")
        row = dict(function=f, dim=d, seed=seed, block=block, mode=mode,
                   **dict(zip(COLUMNS, fields)))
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
            if len(results) % 360 == 0:
                print(len(results), flush=True)
    save(args.out / "runs.csv.gz", results)
