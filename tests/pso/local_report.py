"""Verify local-search budgets, paired runs and summary statistics."""
import argparse
from itertools import product
from pathlib import Path
from statistics import median

from boundaries import BUDGETS
from boundary_report import validate
from compare import TARGET, require, write
from extended import FUNCTIONS, read
from local_search import METHODS, BLOCKS, cases, run


def check(rows, *, mixed=False):
    validate(rows)
    previous = {}
    for r in rows:
        n, b, probes, hit, events, first = (int(r[k]) for k in
            ("evaluations", "block", "probes", "first_hit", "events", "first_event"))
        require(probes == n//5 and n % (5*b) == 0, "unequal local budget")
        local_hit = hit > 0 and (hit-1) % (5*b) >= 4*b
        require(int(r["local_hits"]) == int(local_hit), "first hit phase")
        for field in ("probes", "gains", "improved_blocks", "skipped", "events"):
            value = int(r[field])
            require(previous.get(field, 0) <= value, "decreasing " + field)
            previous[field] = value
        limit = probes//2 if r["method"] == "coordinate" else probes
        require(int(local_hit) <= int(r["improved_blocks"]) <= probes//b, "block gains")
        require(int(r["improved_blocks"]) <= int(r["gains"]) <= limit, "local gains")
        require(mixed or r["method"] == "simplex" or int(r["skipped"]) == 0, "rejected request")
        require(events == int(r["resets"]) <= (n-probes-20)//2000, "restart count")
        require(float(r["inertia"]) == 0.7298 and 0 <= float(r["spread"]) <= 0.500001,
                "swarm")
        if events:
            swarm_calls = first - (first//(5*b))*b
            require(0 < first < n and (not hit or first < hit) and
                    (first-1) % (5*b) < 4*b and swarm_calls >= 2020 and
                    (swarm_calls-20) % 2000 == 0, "restart window")
            require(0 <= float(r["event_spread"]) < 0.001 and
                    float(r["event_error"]) > TARGET, "collapse")
        else:
            require(not first, "unexpected event")


def load(folder):
    data = {}
    for r in read(folder / "runs.csv.gz"):
        k = (r["function"], int(r["dim"]), int(r["seed"]), int(r["block"]),
             r["method"], int(r["evaluations"]))
        require(k not in data, "duplicate")
        data[k] = r
    require(len(data) == len(list(cases()))*len(BUDGETS), "coverage")
    for case in cases():
        rows = [data[case + (n,)] for n in BUDGETS]
        check(rows)
        ref = data[case[:3] + (BLOCKS[0], METHODS[0], BUDGETS[0])]
        require(rows[0]["initial"] == ref["initial"], "unpaired starts")
    return data


def aggregate(data):
    for n, b, m, f, d in product(BUDGETS, BLOCKS, METHODS, FUNCTIONS, (10, 20)):
        rows = [data[f, d, seed, b, m, n] for seed in range(10, 60)]
        values = [float(r["error"]) for r in rows]
        result = dict(evaluations=n, block=b, method=m, function=f, dim=d,
                      probes=n//5, hits=sum(x <= TARGET for x in values),
                      median_error=median(values),
                      local_hits=sum(int(r["local_hits"]) for r in rows),
                      skipped=sum(int(r["skipped"]) for r in rows),
                      median_improved_blocks=median(int(r["improved_blocks"]) for r in rows))
        for other in METHODS:
            ref = [float(data[f, d, seed, b, other, n]["error"]) for seed in range(10, 60)]
            result["wins_vs_" + other] = sum(x < y for x, y in zip(values, ref))
            result["losses_vs_" + other] = sum(x > y for x, y in zip(values, ref))
        yield result


def smoke(exe):
    starts = set()
    for b, m in product(BLOCKS, METHODS):
        case = ("rosenbrock", 20, 30, b, m)
        rows = run(exe, case)
        check(rows)
        starts.add(rows[0]["initial"])
        require(int(rows[-1]["improved_blocks"]) > 0, "inactive local solver")
        require(rows == run(exe, case), "replay")
    require(len(starts) == 1, "initialisation")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path, nargs="?")
    parser.add_argument("--summary", type=Path)
    parser.add_argument("--smoke")
    args = parser.parse_args()
    if args.smoke:
        smoke(args.smoke)
    elif args.folder:
        results = list(aggregate(load(args.folder)))
        if args.summary:
            write(args.summary, results)
        else:
            require(read(args.folder / "summary.csv") ==
                    [{k: str(v) for k, v in row.items()} for row in results], "summary")
        print("budget block method hits local_hits skipped wins_vs_coordinate losses_vs_coordinate")
        for n, b, m in product(BUDGETS, BLOCKS, METHODS):
            group = [r for r in results if (r["evaluations"], r["block"], r["method"]) == (n, b, m)]
            print(n, b, m, *(sum(r[k] for r in group) for k in
                  ("hits", "local_hits", "skipped", "wins_vs_coordinate", "losses_vs_coordinate")))
    else:
        parser.error("supply a folder or --smoke executable")
