"""Report feasibility separately from relative error on successful tours."""
import csv
import statistics
import sys
from collections import Counter, defaultdict

from compare import METHODS, require


def summary(source):
    groups = defaultdict(list)
    pairs = defaultdict(dict)
    for row in csv.DictReader(source):
        family, n, method = row["family"], int(row["n"]), row["method"]
        key = family, n, int(row["instance"]), int(row["seed"])
        require(method not in pairs[key], "duplicate trial")
        pairs[key][method] = int(row["cost"])
        for group in [(family, n), ("all", n), ("all", 0)]:
            groups[group, method].append(row)
    require(len(pairs) == 1080 and all(set(x) == set(METHODS) for x in pairs.values()),
            "expected 36 instances, 30 seeds and four methods")
    print("family n method runs feasible128/512/2048 hits valid% gap128% gap512% gap2048% median_ms")
    for (group, method), rows in sorted(groups.items()):
        errors, feasible = [], []
        for field in ("at128", "at512", "cost"):
            values = [100 * (int(r[field]) / int(r["optimum"]) - 1)
                      for r in rows if int(r[field]) >= 0]
            feasible.append(str(len(values)))
            errors.append(f"{statistics.mean(values):.2f}" if values else "NA")
        hits = sum(r["cost"] == r["optimum"] for r in rows)
        valid = statistics.mean(int(r["valid"]) / int(r["evaluations"]) for r in rows)
        elapsed = statistics.median(float(r["elapsed_us"]) for r in rows)
        print(*group, method, len(rows), "/".join(feasible), hits, f"{100 * valid:.2f}",
              *errors, f"{elapsed / 1000:.3f}")

    for other in METHODS[1:]:
        counts = Counter()
        differences = defaultdict(list)
        for key, costs in pairs.items():
            a, b = costs["aco"], costs[other]
            if min(a, b) < 0:
                counts["infeasible"] += 1
            else:
                differences[key[:3]].append(a - b)
                counts["win" if a < b else "loss" if a > b else "tie"] += 1
        print("ACO vs", other, dict(counts))
        totals = [sum(d) for d in differences.values() if len(d) == 30]
        print("By mean cost on fully paired graphs", sum(d < 0 for d in totals),
              "wins", totals.count(0), "ties", sum(d > 0 for d in totals), "losses")


if __name__ == "__main__":
    with open(sys.argv[1], encoding="ascii", newline="") as stream:
        summary(stream)
