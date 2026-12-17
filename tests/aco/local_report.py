"""Validate 2-opt quotas, deterministic prefixes and paired tour costs."""
import argparse
import csv
from pathlib import Path

from compare import LOCAL, check_local, require
from cross_report import fixed_records, paired, read_trials
from time_report import aggregate, load
from timed import BUDGETS


def check_counts(rows):
    previous = (0, 0, 0, 0)
    for row in sorted(rows, key=lambda r: int(r["evaluations"])):
        check_local(row)
        counts = tuple(int(row[x]) for x in ("evaluations", "valid", "probes", "moves"))
        attempts, valid, probes, moves = (a - b for a, b in zip(counts, previous))
        require(0 <= valid <= attempts and 0 <= moves <= probes, "inconsistent 2-opt prefix")
        previous = counts


def report(args):
    graphs = None
    if args.tsplib:
        from tsplib_cases import cases
        inputs, refs = cases(args.tsplib)
        graphs = {(name, n, i): g for name, n, i, g in inputs}
        fixed = read_trials(args.fixed, graphs)
        for (k, _), row in fixed.items():
            require(int(row["optimum"]) == refs[k[2]]["optimum"], "wrong TSPLIB optimum")
            require(int(row["valid"]) == 2048, "invalid tour on a complete graph")
    else:
        fixed = fixed_records(args.fixed, args.reference, LOCAL[::2])
    selected, repeats = load(args.timed, args.fixed, LOCAL, graphs)
    for (k, _), row in fixed.items():
        snapshots = [block[k, ms] for block in repeats for ms in BUDGETS]
        check_counts([row] + snapshots)
        if args.tsplib:
            require(all(r["valid"] == r["evaluations"] for r in snapshots), "invalid timed tour")
        if k[-1] in ("aco_2opt", "erx_greedy_2opt"):
            require(int(row["probes"]) == 16384, f"unmatched primary budget at {k}")
    records = {**fixed, **selected}
    rows = list(aggregate(records))
    if args.summary:
        with args.summary.open("x", encoding="ascii", newline="") as f:
            writer = csv.DictWriter(f, fieldnames=list(rows[0]), lineterminator="\n")
            writer.writeheader()
            writer.writerows(rows)
    for row in rows:
        if not row["n"]:
            print(*row.values())
    for ms in (0,) + BUDGETS:
        for method in LOCAL[::2]:
            paired(records, ms, method + "_2opt", method)
        paired(records, ms, "erx_greedy_2opt", "aco_2opt")
    for i, block in enumerate(repeats):
        for row in aggregate(block):
            if not row["n"] and row["method"].endswith("_2opt"):
                print("repeat", i, row["ms"], row["method"], row["mean_gap_pct"])


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("fixed", type=Path)
    parser.add_argument("timed", type=Path)
    source = parser.add_mutually_exclusive_group()
    source.add_argument("--tsplib", type=Path, help="directory with verified TSPLIB inputs")
    source.add_argument("--reference", type=Path, default=Path("docs/tsp-cross-fixed.csv.gz"))
    parser.add_argument("--summary", type=Path, help="new summary CSV")
    report(parser.parse_args())
