"""Adapt Hill search directions on the rotated ellipsoid within the PSO harness."""
import argparse
from concurrent.futures import ThreadPoolExecutor
from itertools import product
from pathlib import Path

from extended import save
from joint import checkpoints
from million import BLOCK, DIMS, SEEDS
from validation import FULL, REVERSED

ORDERS = (FULL, REVERSED)
SHAPES = ("isotropic", "diagonal", "direction", "full", "scheduled")


def cases(d):
    return product((d,), SEEDS, ORDERS, SHAPES)


def run(exe, case):
    d, seed, order, shape = case
    return checkpoints(exe, (d, "ellipsoid", seed, BLOCK, order), million=True, shape=shape)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("exe")
    parser.add_argument("out", type=Path)
    parser.add_argument("--jobs", type=int, default=1)
    args = parser.parse_args()
    args.out.mkdir()
    with ThreadPoolExecutor(args.jobs) as pool:
        for d in DIMS:
            rows = []
            for batch in pool.map(lambda case: run(args.exe, case), cases(d)):
                rows.extend(batch)
                if len(rows) % 120 == 0:
                    print(d, len(rows)//3, flush=True)
            save(args.out / f"runs{d}.csv.gz", rows)
