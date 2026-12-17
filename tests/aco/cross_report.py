"""Check both crossover datasets and report paired comparisons against OX."""
import argparse
from collections import defaultdict
import csv
import gzip
from pathlib import Path

from compare import METHODS, check_trial, require
from crossovers import CROSS
from instances import instances
from time_report import aggregate, key, load
from timed import BUDGETS


def read_trials(path, graphs):
    records = {}
    with gzip.open(path, "rt", encoding="ascii") as f:
        for row in csv.DictReader(f):
            k = key(row)
            require((k, 0) not in records, "duplicate fixed run")
            check_trial(row, graphs[k[:3]], int(row["optimum"]))
            require(float(row["elapsed_us"]) >= 0, "negative time")
            records[k, 0] = row
    return records


def fixed_records(path, reference, controls=METHODS):
    graphs = {(fam, n, i): g for fam, n, i, g in instances()}
    records = read_trials(path, graphs)
    opener = gzip.open if reference.suffix == ".gz" else open
    with opener(reference, "rt", encoding="ascii") as f:
        baseline = {key(r): r for r in csv.DictReader(f) if r["method"] in controls}
    require({k for k, _ in records if k[-1] in controls} == set(baseline), "control coverage")
    for (k, _), row in records.items():
        require(row["optimum"] == baseline[k[:-1] + ("aco",)]["optimum"], "wrong optimum")
        if k in baseline:
            require(all(row[field] == value for field, value in baseline[k].items()
                        if field != "elapsed_us"), f"changed control {k}")
    return records


def paired(records, ms, method, control):
    differences = defaultdict(list)
    for (k, t), row in records.items():
        if t != ms or k[-1] != method:
            continue
        a = int(row["cost"])
        b = int(records[k[:-1] + (control,), ms]["cost"])
        if min(a, b) >= 0:
            differences[k[:3]].append(a - b)
    seeds = [d for group in differences.values() for d in group]
    graphs = [sum(group) for group in differences.values() if len(group) == 30]
    print(ms, method, "vs", control, "W/T/L (paired runs, complete graphs)",
          *[(sum(d < 0 for d in data), data.count(0), sum(d > 0 for d in data))
            for data in (seeds, graphs)])


def report(args):
    records = fixed_records(args.fixed, args.reference)
    selected, repeats = load(args.timed, args.fixed, CROSS)
    records.update(selected)
    rows = list(aggregate(records))
    if args.summary:
        with args.summary.open("x", encoding="ascii", newline="") as f:
            writer = csv.DictWriter(f, fieldnames=list(rows[0]), lineterminator="\n")
            writer.writeheader()
            writer.writerows(rows)
    for row in rows:
        if row["n"] == 0:
            print(*row.values())
    for ms in (0,) + BUDGETS:
        for method in CROSS[4:]:
            paired(records, ms, method, "ga_greedy" if method.endswith("_greedy") else "ga")
        paired(records, ms, "erx_greedy", "aco")
    for i, block in enumerate(repeats):
        for row in aggregate(block):
            if row["n"] == 0 and row["method"] in ("ga_greedy", "erx_greedy", "aco"):
                print("repeat", i, row["ms"], row["method"], row["mean_gap_pct"])


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("fixed", type=Path)
    parser.add_argument("timed", type=Path)
    parser.add_argument("--reference", type=Path, default=Path("docs/tsp-comparison.csv"))
    parser.add_argument("--summary", type=Path, help="new summary CSV")
    report(parser.parse_args())
