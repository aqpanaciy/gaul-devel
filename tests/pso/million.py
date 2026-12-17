"""Follow the validated PSO policies to one million calls without restarts at checkpoints."""
import argparse
from concurrent.futures import ThreadPoolExecutor
from itertools import product
from pathlib import Path

from extended import save
from joint import checkpoints
from validation import BLOCK, FUNCTIONS, SEEDS, VARIANTS

DIMS = (20, 40)
BUDGETS = (200000, 500000, 1000000)


def cases():
    priority = ("rosenbrock", "ellipsoid")
    order = priority + tuple(f for f in FUNCTIONS if f not in priority)
    return product(order, DIMS, SEEDS, VARIANTS)


def run(exe, case):
    f, d, s, v = case
    return checkpoints(exe, (d, f, s, BLOCK, v), million=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("exe")
    parser.add_argument("out", type=Path)
    parser.add_argument("--jobs", type=int, default=1)
    args = parser.parse_args()
    args.out.mkdir()
    with ThreadPoolExecutor(args.jobs) as pool:
        for f in dict.fromkeys(case[0] for case in cases()):
            subset = [case for case in cases() if case[0] == f]
            rows = []
            for batch in pool.map(lambda case: run(args.exe, case), subset):
                rows.extend(batch)
            save(args.out / (f + ".csv.gz"), rows)
            print(f, len(rows), flush=True)
