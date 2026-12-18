"""Summarize paired scaling runs from the compact CSV files."""
from collections import defaultdict
from itertools import product
from pathlib import Path
from statistics import median
import sys

from pilot import read, table
from scaling import TASKS, CASES, BUDGET, SIZES, SEEDS


def groups(rows, fields):
    result = defaultdict(list)
    for row in rows:
        result[tuple(row[k] for k in fields)].append(row)
    for key, group in result.items():
        yield dict(zip(fields, key)), group


def ratios(rows, numerator, denominator):
    return median(float(r[numerator])/float(r[denominator]) for r in rows)


def costs(rows):
    index = {(r["task"], r["size"], r["mode"], r["cost"], r["seed"]): r
             for r in rows if r["algorithm"] == "scan"}
    for key, group in groups(rows, ("task", "size", "mode", "cost", "algorithm")):
        for row in group:
            baseline = index[tuple(row[k] for k in ("task", "size", "mode", "cost", "seed"))]
            row["base_time"] = baseline["seconds"]
            row["base_selection"] = baseline["selection_s"]
        yield dict(**key, **{k: median(float(r[k]) for r in group)
                            for k in ("seconds", "selection_s", "peak_bytes",
                                      "median_front", "overflow")},
                   selection_share=ratios(group, "selection_s", "seconds"),
                   speedup=ratios(group, "base_time", "seconds"),
                   selection_speedup=ratios(group, "base_selection", "selection_s"),
                   faster=sum(float(r["base_time"]) > float(r["seconds"]) for r in group))


def cells(rows):
    for key, group in groups(rows, ("task", "size", "mode", "kind", "calls", "generation")):
        segments = 5 if key["task"] == "zdt3" else 1
        result = dict(**key, full=sum(int(r["covered"]) == segments for r in group))
        for k in ("igd", "hv", "gd", "covered", "unique", "duplicate_fraction",
                  "spread", "spread_1", "spread_2", "spread_3", "spread_4", "spread_5"):
            values = [float(r[k]) for r in group if r[k]]
            result[k] = median(values) if values else None
        yield result


def fronts(rows):
    for key, group in groups(rows, ("pool", "target", "front", "shape")):
        if sorted(int(r["repeat"]) for r in group) != list(range(8)):
            raise ValueError(key)
        yield dict(**key, scan_s=median(float(r["scan_s"]) for r in group),
                   heap_s=median(float(r["heap_s"]) for r in group),
                   speedup=ratios(group, "scan_s", "heap_s"))


def report(folder):
    timing = read(folder/"timing.csv")
    quality = read(folder/"quality.csv")
    expected = {(t, str(n), m, str(s), a, str(c))
                for t, n, (m, a), s in product(TASKS, SIZES, CASES, SEEDS)
                for c in ((0, 256) if t == "zdt3" else (0,))}
    checkpoints = {(t, n, m, s, kind, str(calls), str(calls//int(n)-1))
                   for t, n, m, s, _, _ in expected
                   for kind in ("archive", "survivors") for calls in (100*int(n), BUDGET)}
    hashes = {}
    for r in timing:
        key = tuple(r[k] for k in ("task", "size", "mode", "seed"))
        expected.remove((*key, r["algorithm"], r["cost"]))
        if hashes.setdefault(key, r["trajectory_sha256"]) != r["trajectory_sha256"]:
            raise ValueError(key)
    for r in quality:
        checkpoints.remove(tuple(r[k] for k in ("task", "size", "mode", "seed",
                                                "kind", "calls", "generation")))
    synthetic = list(fronts(read(folder/"front_cost.csv")))
    if expected or checkpoints or len(synthetic) != 82:
        raise ValueError("incomplete study")
    table(folder/"costs.csv", list(costs(timing)))
    table(folder/"cells.csv", list(cells(quality)))
    table(folder/"fronts.csv", synthetic)


if __name__ == "__main__":
    report(Path(sys.argv[1]))
