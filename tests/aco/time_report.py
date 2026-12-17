"""Validate timed trials against the same search prefixes as the evaluation study."""
import argparse
import csv
import gzip
from collections import Counter, defaultdict
from pathlib import Path
from statistics import mean, median

from compare import METHODS, require
from instances import cost, instances
from timed import BUDGETS


def key(row):
    return (row["family"], int(row["n"]), int(row["instance"]),
            int(row["seed"]), row["method"])


def load(path, reference, methods=METHODS, graphs=None):
    opener = gzip.open if reference.suffix == ".gz" else open
    with opener(reference, "rt", encoding="ascii") as f:
        baseline = {key(r): r for r in csv.DictReader(f)}
    if graphs is None:
        graphs = {(fam, n, i): g for fam, n, i, g in instances()}
    expected = {graph + (seed, m) for graph in graphs for seed in range(30) for m in methods}
    require(set(baseline) == expected, "incomplete evaluation baseline")
    samples = defaultdict(dict)
    with gzip.open(path, "rt", encoding="ascii") as f:
        for r in csv.DictReader(f):
            k = key(r)
            ms, rep = int(r["ms"]), int(r["repeat"])
            group = samples[k, ms]
            require(ms in BUDGETS and rep in range(3) and rep not in group, "invalid repeat")
            require(r["optimum"] == baseline[k]["optimum"], "different reference optimum")
            value, valid, n = int(r["cost"]), int(r["valid"]), int(r["evaluations"])
            require(0 <= valid <= n and 0 <= float(r["last_us"]) <= ms * 1000, "deadline")
            require(float(r["elapsed_us"]) >= max(BUDGETS) * 1000, "early stop")
            if valid:
                require(cost(graphs[k[:3]], list(map(int, r["tour"].split()))) ==
                        value >= int(r["optimum"]), "invalid timed solution")
            else:
                require(value == -1 and not r["tour"], "invalid missing result")
            group[rep] = r
    require(len(samples) == len(expected) * len(BUDGETS), "incomplete report")
    selected, repeats = {}, [dict() for _ in range(3)]
    for k, base in baseline.items():
        # The timed snapshots and fixed-budget checkpoints
        # belong to the same deterministic search trajectory.
        prefix = [(count, int(base[field])) for count, field in
                  [(128, "at128"), (512, "at512"), (2048, "cost")]]
        if int(base["first_best"]):
            prefix.append((int(base["first_best"]), int(base["cost"])))
        for ms in BUDGETS:
            rows = samples[k, ms]
            require(len(rows) == 3, "missing repetition")
            for rep, r in rows.items():
                repeats[rep][k, ms] = r
                attempts, value = int(r["evaluations"]), int(r["cost"])
                prefix.append((attempts, value))
                if attempts < int(base["first_best"]):
                    require(value == -1 or value > int(base["cost"]), "premature best")
                if ms != BUDGETS[0]:
                    prev = samples[k, BUDGETS[BUDGETS.index(ms)-1]][rep]
                    require(int(prev["evaluations"]) <= attempts, "decreasing count")
            # Pick the middle throughput, never the best of three solutions.
            selected[k, ms] = sorted(rows.values(), key=lambda r: int(r["evaluations"]))[1]
        previous_n, previous_cost = -1, float("inf")
        for count, value in sorted(prefix):
            current = float("inf") if value < 0 else value
            require(current <= previous_cost and (count != previous_n or current == previous_cost),
                    f"inconsistent trajectory for {k} at {count}")
            previous_n, previous_cost = count, current
    return selected, repeats


def aggregate(records):
    groups = defaultdict(list)
    for (k, ms), r in records.items():
        family, n, _, _, method = k
        for group in ((family, n), ("all", n), ("all", 0)):
            groups[(ms,) + group + (method,)].append(r)
    for (ms, family, n, method), rows in sorted(groups.items()):
        feasible = [r for r in rows if int(r["valid"])]
        gaps = [100 * (int(r["cost"]) / int(r["optimum"]) - 1) for r in feasible]
        summary = dict(ms=ms, family=family, n=n, method=method, runs=len(rows),
                       feasible=len(feasible), hits=gaps.count(0),
                       mean_gap_pct=f"{mean(gaps):.3f}" if gaps else "NA",
                       median_evaluations=median(int(r["evaluations"]) for r in rows))
        if "probes" in rows[0]:
            summary.update(median_probes=median(int(r["probes"]) for r in rows),
                           median_moves=median(int(r["moves"]) for r in rows),
                           full_quota=sum(int(r["probes"]) == 16384 for r in rows))
        yield summary


def paired(records):
    for ms in BUDGETS:
        for method in METHODS[1:]:
            pairs, by_graph = Counter(), defaultdict(list)
            for (k, t), row in records.items():
                if t != ms or k[-1] != "aco":
                    continue
                a = int(row["cost"])
                b = int(records[k[:-1] + (method,), ms]["cost"])
                if min(a, b) < 0:
                    pairs["unpaired"] += 1
                else:
                    pairs["win" if a < b else "loss" if a > b else "tie"] += 1
                    by_graph[k[:3]].append(a - b)
            totals = [sum(v) for v in by_graph.values() if len(v) == 30]
            print(ms, "ms ACO vs", method, dict(pairs), "fully paired graph W/T/L",
                  sum(v < 0 for v in totals), totals.count(0), sum(v > 0 for v in totals))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("input", type=Path)
    parser.add_argument("--baseline", type=Path,
                        default=Path(__file__).resolve().parents[2] / "docs/tsp-comparison.csv")
    parser.add_argument("--summary", type=Path)
    args = parser.parse_args()
    records, repeats = load(args.input, args.baseline)
    rows = list(aggregate(records))
    if args.summary:
        with args.summary.open("x", encoding="ascii", newline="") as output:
            writer = csv.DictWriter(output, fieldnames=list(rows[0]), lineterminator="\n")
            writer.writeheader()
            writer.writerows(rows)
    for row in rows:
        if row["family"] == "all" and not row["n"]:
            print(row)
    paired(records)
    for i, repeat in enumerate(repeats):
        final = [r for r in aggregate(repeat) if not r["n"] and r["ms"] == max(BUDGETS)]
        print("20 ms, repeat", i, "(feasible, mean error %)",
              {r["method"]: (r["feasible"], r["mean_gap_pct"]) for r in final})
