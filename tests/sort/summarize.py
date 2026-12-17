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


def cases(label, paths, compare, recheck=False, repeat_small=False):
    groups = {}
    for path in paths:
        with path.open(newline="") as stream:
            for row in csv.DictReader(stream):
                key = row["case"], row["rank"], int(row["n"]), int(row["generations"])
                groups.setdefault(key, []).append(row)
    expected = {(case, rank, n, 0 if case == "sort" else 100 if n == 100 else 3)
                for case in ("sort", "evolution")
                for rank in ("default", "custom") for n in (16, 100, 1000, 10000)}
    if compare or any(n == 16 and gens == 100 for _, _, n, gens in groups):
        expected.update(("evolution", rank, 16, 100) for rank in ("default", "custom"))
    if recheck:
        expected = {("evolution", "default", 16, 3), ("evolution", "default", 100, 100)}
    if repeat_small:
        expected = {key for key in expected if key[0] == "evolution" and key[2] <= 100}
    if set(groups) != expected:
        raise ValueError(f"{label}: missing or unexpected cases")
    return groups


def metrics(label, key, rows, columns):
    if [int(row["pair"]) for row in rows] != list(range(30)):
        raise ValueError(f"{label}: incomplete pairs for {key}")
    counts = {tuple(int(row[col]) for col in columns) for row in rows}
    if len(counts) != 1:
        raise ValueError(f"{label}: inconsistent operation counts for {key}")
    return counts.pop()


def gate(key, old, new):
    limit = 1.05 if key[0] == "evolution" else 0.90 if key[2] >= 1000 else None
    return "info" if limit is None else "pass" if new / old <= limit else "fail"


def summarize(label, paths):
    for key, rows in cases(label, paths, False).items():
        counts = metrics(label, key, rows, METRICS)
        old, p95_old = times(row["shuffle_ns"] for row in rows)
        new, p95_new = times(row["guarded_ns"] for row in rows)
        delta = 100 * (new / old - 1)
        elapsed = [round(x, 4) for x in (old, p95_old, new, p95_new)]
        yield (label, *key, *elapsed, f"{delta:.2f}", gate(key, old, new), *counts)


def compare(label, paths, recheck=False, intro=False, integrated=False, repeat_small=False):
    names = ("shuffle", "merge", "intro") if intro else ("shuffle", "qsort", "merge", "tim")
    if integrated:
        names = ("shuffle", "integrated")
    columns = INTRO_METRICS if intro else COMPARE_METRICS
    for key, rows in cases(label, paths, True, recheck, repeat_small).items():
        groups = {name: [] for name in names}
        for row in rows:
            if row["algorithm"] not in groups:
                raise ValueError(f"{label}: unexpected algorithm for {key}")
            groups[row["algorithm"]].append(row)
        medians = {}
        for name, samples in groups.items():
            counts = metrics(label, (*key, name), samples, columns)
            median, p95 = times(row["ns"] for row in samples)
            medians[name] = median
            baseline = medians["shuffle"]
            verdict = "reference" if name == "shuffle" else gate(key, baseline, median)
            if integrated and name == "integrated":
                comparisons, peak, sorts, allocations, fallbacks = counts
                if key[1] == "custom":
                    baseline_calls = int(groups["shuffle"][0]["comparisons"])
                    if comparisons != baseline_calls or peak or allocations or fallbacks != sorts:
                        raise ValueError(f"{label}: custom rank did not retain shuffle for {key}")
                    if key[0] == "sort":
                        verdict = "compatibility"
                elif fallbacks or not allocations:
                    raise ValueError(f"{label}: expected built-in merge for {key}")
            change = 100 * (median / baseline - 1)
            yield (label, *key, name, round(median, 4), p95, f"{change:.2f}", verdict, *counts)


METRICS = ("shuffle_comparisons", "guarded_comparisons",
           "peak_bytes", "sorts", "allocations", "fallbacks")
COMPARE_METRICS = ("comparisons", *METRICS[2:])
INTRO_METRICS = (*COMPARE_METRICS, "heaps")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--compare", action="store_true", help="read four-way --compare samples")
    mode.add_argument("--intro", action="store_true", help="read shuffle, merge and introsort samples")
    mode.add_argument("--integrated", action="store_true", help="compare library Merge Sort with shuffle")
    mode.add_argument("--integrated-small", action="store_true", help="repeat short library evolution cases")
    mode.add_argument("--recheck", action="store_true", help="read small --recheck samples")
    parser.add_argument("runs", metavar="LABEL=FILE", nargs="+")
    args = parser.parse_args()
    integrated = args.integrated or args.integrated_small
    multi = args.compare or args.recheck or args.intro or integrated
    writer = csv.writer(sys.stdout, lineterminator="\n")
    prefix = ("compiler", "case", "rank", "n", "generations")
    if multi:
        columns = INTRO_METRICS if args.intro else COMPARE_METRICS
        writer.writerow((*prefix, "algorithm", "median_ns", "p95_ns", "change_pct", "gate", *columns))
    else:
        writer.writerow((*prefix, "shuffle_median_ns", "shuffle_p95_ns",
                         "guarded_median_ns", "guarded_p95_ns", "change_pct", "gate", *METRICS))
    runs = {}
    for arg in args.runs:
        name, filename = arg.split("=", 1)
        runs.setdefault(name, []).append(Path(filename))
    for name, paths in runs.items():
        if multi:
            writer.writerows(compare(name, paths, args.recheck, args.intro, integrated, args.integrated_small))
        else:
            writer.writerows(summarize(name, paths))
