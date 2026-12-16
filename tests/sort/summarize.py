"""Validate complete sort_study runs and print one CSV summary per input case."""
import argparse
import csv
import math
from pathlib import Path
import statistics
import sys


def times(values):
    ordered = sorted(map(float, values))
    if not all(math.isfinite(x) and x > 0 for x in ordered):
        raise ValueError("Invalid elapsed time")
    return statistics.median(ordered), ordered[math.ceil(0.95 * len(ordered)) - 1]


def summarize(label, paths):
    groups = {}
    for path in paths:
        with path.open(newline="") as stream:
            for row in csv.DictReader(stream):
                key = row["case"], row["rank"], int(row["n"]), int(row["generations"])
                groups.setdefault(key, []).append(row)
    expected = {(case, rank, n, 0 if case == "sort" else 100 if n == 100 else 3)
                for case in ("sort", "evolution")
                for rank in ("default", "custom") for n in (16, 100, 1000, 10000)}
    if any(n == 16 and gens == 100 for _, _, n, gens in groups):
        expected.update(("evolution", rank, 16, 100) for rank in ("default", "custom"))
    if set(groups) != expected:
        raise ValueError(f"{label}: missing or unexpected cases")
    for key, rows in groups.items():
        if [int(row["pair"]) for row in rows] != list(range(30)):
            raise ValueError(f"{label}: incomplete pairs for {key}")
        counts = {tuple(int(row[col]) for col in METRICS) for row in rows}
        if len(counts) != 1:
            raise ValueError(f"{label}: inconsistent operation counts for {key}")
        old, p95_old = times(row["shuffle_ns"] for row in rows)
        new, p95_new = times(row["guarded_ns"] for row in rows)
        delta = 100 * (new / old - 1)
        limit = 5 if key[0] == "evolution" else -10 if key[2] >= 1000 else None
        verdict = "info" if limit is None else "pass" if delta <= limit else "fail"
        elapsed = [round(x, 4) for x in (old, p95_old, new, p95_new)]
        yield (label, *key, *elapsed, f"{delta:.2f}", verdict, *counts.pop())


METRICS = ("shuffle_comparisons", "guarded_comparisons",
           "peak_bytes", "sorts", "allocations", "fallbacks")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("runs", metavar="LABEL=FILE", nargs="+")
    writer = csv.writer(sys.stdout, lineterminator="\n")
    writer.writerow(("compiler", "case", "rank", "n", "generations", "shuffle_median_ns", "shuffle_p95_ns",
                     "guarded_median_ns", "guarded_p95_ns", "change_pct", "gate", *METRICS))
    runs = {}
    for arg in parser.parse_args().runs:
        name, filename = arg.split("=", 1)
        runs.setdefault(name, []).append(Path(filename))
    for name, paths in runs.items():
        writer.writerows(summarize(name, paths))
