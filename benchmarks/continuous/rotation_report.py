"""Reduce three wall-clock measurements to one observation per paired case."""
import argparse
from collections import defaultdict
import csv
import hashlib
from itertools import product
from pathlib import Path
from statistics import median

from rotation import BUDGETS, METHODS, SEEDS, SIZES, TASK_LIST
from study import save


def reduce_runs(path):
    trials = defaultdict(list)
    starts = {}
    with path.open() as stream:
        for row in csv.DictReader(stream):
            key = row["task"], int(row["n"]), int(row["rotation"]), int(row["seed"]), row["method"]
            instance = key[0], key[1], key[3]
            if starts.setdefault(instance, row["initial"]) != row["initial"]:
                raise ValueError(f"Unpaired initialization: {instance}")
            if (int(row["50ms_calls"]) > int(row["100ms_calls"]) or
                    float(row["50ms_error"]) < float(row["100ms_error"])):
                raise ValueError(key)
            trials[key].append(row)
    if set(trials) != set(product(TASK_LIST, SIZES, range(4), SEEDS, METHODS)):
        raise ValueError("Incomplete trial matrix")
    observations = []
    for key, group in sorted(trials.items()):
        task, n, rotation, seed, method = key
        if sorted(r["repeat"] for r in group) != ["0", "1", "2"]:
            raise ValueError(key)
        if len({(r["100k_error"], r["100k_hit"]) for r in group}) != 1:
            raise ValueError(f"Failed replay: {key}")
        for budget in BUDGETS:
            errors = [float(r[budget+"_error"]) for r in group]
            calls = [int(r[budget+"_calls"]) for r in group]
            elapsed = [float(r[budget+"_seconds"]) for r in group]
            hits = sum(x <= 1e-6 for x in errors)
            observations.append(dict(task=task, n=n, rotation=rotation, seed=seed, method=method,
                                     budget=budget, error=median(errors), calls=median(calls),
                                     ms=1000*median(elapsed), hit=int(hits >= 2),
                                     mixed=int(0 < hits < 3)))
    return observations


def paired(rows):
    """Compare methods within the same orientation, task, size and seed."""
    for rotated, budget in product((False, True), BUDGETS):
        pairs = defaultdict(dict)
        for r in rows:
            if bool(r["rotation"]) == rotated and r["budget"] == budget:
                key = r["task"], r["n"], r["rotation"], r["seed"]
                pairs[key][r["method"]] = r
        outcomes = defaultdict(int)
        ratios = []
        for pair in pairs.values():
            jade, shade = (pair[m] for m in METHODS)
            outcomes[(jade["hit"], shade["hit"])] += 1
            if budget == "100k":
                ratios.append(shade["ms"] / jade["ms"])
            else:
                ratios.append(jade["calls"] / shade["calls"])
        yield dict(orientation="rotated" if rotated else "identity", budget=budget,
                   both=outcomes[1, 1], jade_only=outcomes[1, 0],
                   shade_only=outcomes[0, 1], neither=outcomes[0, 0],
                   median_jade_to_shade_throughput=median(ratios))


def summarize(rows, rotated):
    for budget, method in product(BUDGETS, METHODS):
        group = [r for r in rows if r["budget"] == budget and r["method"] == method
                 and bool(r["rotation"]) == rotated]
        yield dict(orientation="rotated" if rotated else "identity", budget=budget,
                   method=method, trials=len(group), hits=sum(r["hit"] for r in group),
                   mixed=sum(r["mixed"] for r in group),
                   median_calls=median(r["calls"] for r in group),
                   median_ms=median(r["ms"] for r in group),
                   median_error=median(r["error"] for r in group))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("raw", type=Path)
    parser.add_argument("out", type=Path)
    args = parser.parse_args()
    rows = reduce_runs(args.raw / "timing.csv")
    cells, totals = [], []
    for rotated in (False, True):
        for task, n in product(TASK_LIST, SIZES):
            batch = [r for r in rows if r["task"] == task and r["n"] == n]
            cells.extend(dict(task=task, n=n, **r) for r in summarize(batch, rotated))
        for r in summarize(rows, rotated):
            # Absolute errors have different scales across functions.
            del r["median_error"]
            totals.append(r)
    args.out.mkdir(parents=True, exist_ok=True)
    save(args.out / "cells.csv", cells)
    save(args.out / "summary.csv", totals)
    save(args.out / "paired.csv", list(paired(rows)))
    files = [args.raw / "timing.csv", *sorted(args.raw.glob("q*.txt")),
             args.out / "cells.csv", args.out / "summary.csv", args.out / "paired.csv"]
    with (args.out / "SHA256SUMS").open("x", newline="") as stream:
        for path in files:
            print(hashlib.sha256(path.read_bytes()).hexdigest(), path.name, sep="  ", file=stream)


if __name__ == "__main__":
    main()
