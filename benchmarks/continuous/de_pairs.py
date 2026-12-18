"""Audit the DE sweep and summarize paired changes on the independent seeds."""
import argparse
import csv
from itertools import product
import math
from pathlib import Path
import random
from statistics import median

from de_sweep import BASE, CHECK, GRID, TASKS, TUNE, rank, stats
from study import save


def read(directory, label, sizes, seeds, profiles):
    expected = set(product(TASKS, sizes, seeds, profiles))
    groups = {pair: {} for pair in profiles}
    initial = {}
    with (directory / f"{label}-runs.csv").open(newline="") as stream:
        for row in csv.DictReader(stream):
            key = row["task"], int(row["n"]), int(row["seed"])
            pair = float(row["weight"]), float(row["cr"])
            expected.remove((*key, pair))
            if (not row["initial"] or row["algorithm"] != "de" or
                    initial.setdefault(key, row["initial"]) != row["initial"]):
                raise ValueError(f"Unpaired initialization: {key}")
            error = float(row["error"])
            if not math.isfinite(error) or error < 0:
                raise ValueError(f"Invalid error: {key}")
            last = 0
            for field, threshold in (("loose", 1e-2), ("medium", 1e-4), ("strict", 1e-6)):
                hit = int(row[field] or 0)
                if bool(hit) != (error <= threshold) or (hit and not last <= hit <= 100000):
                    raise ValueError(f"Invalid hit: {key}")
                last = hit
            groups[pair][key] = row
    if expected:
        raise ValueError(f"Missing trials: {len(expected)}")
    return groups


def summarize(base, selected):
    rng = random.Random(642853)
    for task, n in product(TASKS, (2, 5, 10, 20)):
        keys = [(task, n, seed) for seed in CHECK]
        delta = [float(selected[k]["error"]) - float(base[k]["error"]) for k in keys]
        samples = sorted(median(rng.choices(delta, k=len(keys))) for _ in range(10000))
        shifts = [bool(selected[k]["strict"]) - bool(base[k]["strict"]) for k in keys]
        yield dict(task=task, n=n, pairs=len(keys), gained=shifts.count(1),
                   lost=shifts.count(-1), error_delta=median(delta),
                   low=samples[249], high=samples[9749])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    grid = read(args.directory, "grid", (10, 20), TUNE, GRID)
    winner = min(grid, key=lambda p: rank(dict(weight=p[0], cr=p[1], **stats(grid[p].values()))))
    print("Selected", winner)
    check = read(args.directory, "check", (2, 5, 10, 20), CHECK, {BASE, winner})
    save(args.output, list(summarize(check[BASE], check[winner])))


if __name__ == "__main__":
    main()
