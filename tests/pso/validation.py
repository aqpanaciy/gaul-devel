"""Validate both starting orders on unseen seeds with matched fixed controls."""
import argparse
from concurrent.futures import ThreadPoolExecutor
from itertools import product
from pathlib import Path

from extended import save
from joint import DIMS, FUNCTIONS, FULL, REVERSED, run

SEEDS = range(80, 130)
BLOCK = 2000
HILL = ("fixed", "alternate-h", "fresh")
SIMPLEX = ("fixed", "alternate-s", "fresh")
VARIANTS = (FULL, REVERSED, HILL, SIMPLEX)


def cases():
    return product(DIMS, FUNCTIONS, SEEDS, (BLOCK,), VARIANTS)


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
            if len(results) % 200 == 0:
                print(len(results), flush=True)
    save(args.out / "runs.csv.gz", results)
