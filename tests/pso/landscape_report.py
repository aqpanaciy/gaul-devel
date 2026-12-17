"""Audit the six-function benchmark and report paired outcomes by budget."""
import argparse
from itertools import product, combinations
from math import cos, sin, sqrt, prod, isclose, ulp
from pathlib import Path
from statistics import median, mean

from compare import TARGET, require, write
from extended import read
from extended_report import objective as original
from landscapes import FUNCTIONS, SEEDS, LANES, DIMS, METHODS, REPEATS, schedule
from race import MARKS, run
from race_report import check_marks


def objective(f, x):
    if f == "griewank":
        y = [120*a for a in x]
        return sum(a*a for a in y)/4000 + (1-prod(cos(a/sqrt(i+1)) for i, a in enumerate(y)))
    if f == "schwefel":
        return max(0, sum(418.9828872724337-a*sin(sqrt(abs(a))) for a in (100*b for b in x)))
    return original(f, x)


def audit(d, method, rows, f, timed):
    # Near the Schwefel optimum, libm differences in y*sin(sqrt(abs(y)))
    # survive cancellation as one unit in the last place of the offset.
    tolerance = ulp(418.9828872724337) if f == "schwefel" else 1e-14
    check_marks(d, method, rows, lambda x: objective(f, x), MARKS[4:] if timed else MARKS,
                abs_tol=tolerance)
    for k in ("lifts", "caps"):
        count = int(rows[0][k])
        require(all(int(r[k]) == count for r in rows), "counter drift")
        require(count >= 0 and (method == "cma" or count == 0), "CMA counters")


def load(folder, *, design=None, validate=audit):
    plan, functions, seeds, methods = (
        (design.schedule, design.FUNCTIONS, design.SEEDS, design.METHODS)
        if design else (schedule, FUNCTIONS, SEEDS, METHODS))
    starts, data = {}, {}
    for lane in LANES:
        groups = {}
        for r in read(folder/f"lane{lane}.csv.gz"):
            k = (int(r["rep"]), r["function"], int(r["dim"]), int(r["seed"]), r["method"])
            groups.setdefault(k, []).append(r)
        require(list(groups) == list(plan(lane)), "case order")
        for (rep, f, d, seed, m), rows in groups.items():
            validate(d, m, rows, f, rep > 0)
            require(starts.setdefault((f, d, seed), rows[0]["initial"]) == rows[0]["initial"],
                    "unpaired initial scores")
            case = data.setdefault((f, d, seed, m), {})
            for r in rows:
                case.setdefault((r["unit"], int(r["limit"])), []).append(r)
    require(set(data) == set(product(functions, DIMS, seeds, methods)), "coverage")
    for case in data.values():
        reference = case["calls", 500000][0]
        for mark in MARKS:
            rows = case[mark]
            require(len(rows) == (1 if mark[0] == "calls" else len(REPEATS)), "repeat count")
            for r in rows:
                if int(r["hit"]) and int(r["hit"]) <= 500000:
                    require(r["hit"] == reference["hit"], "first hit replay")
                if float(r["error"]) <= TARGET and int(r["calls"]) <= 500000:
                    require(r["point"] == reference["point"], "first point replay")
    return data


def comparison(a, b):
    a, b = max(a, TARGET), max(b, TARGET)
    return 0 if isclose(a, b, rel_tol=1e-10) else (1 if a < b else -1)


def report(data, functions=FUNCTIONS, seeds=SEEDS, methods=METHODS):
    summary, pairs = [], []
    for f, d, mark in product(functions, DIMS, MARKS):
        unit, limit = mark
        scores = {}
        for m in methods:
            groups = [data[f, d, seed, m][mark] for seed in seeds]
            scores[m] = [median(float(r["error"]) for r in group) for group in groups]
        for m in methods:
            groups = [data[f, d, seed, m][mark] for seed in seeds]
            calls = [median(int(r["calls"]) for r in group) for group in groups]
            success = [i for i, e in enumerate(scores[m]) if e <= TARGET]
            ranks = [1+sum((1-comparison(e, scores[other][i]))/2
                           for other in methods if other != m)
                     for i, e in enumerate(scores[m])]
            summary.append(dict(function=f, dim=d, unit=unit, limit=limit, method=m,
                                hits=len(success), median_error=median(scores[m]),
                                mean_rank=mean(ranks), median_calls=median(calls),
                                raw_hits=sum(float(r["error"]) <= TARGET for g in groups for r in g),
                                median_hit_calls=median(calls[i] for i in success)
                                if unit == "calls" and success else ""))
        for a, b in combinations(methods, 2):
            outcomes = [comparison(x, y) for x, y in zip(scores[a], scores[b])]
            pairs.append(dict(function=f, dim=d, unit=unit, limit=limit, first=a, second=b,
                              wins=outcomes.count(1), losses=outcomes.count(-1),
                              ties=outcomes.count(0)))
    return summary, pairs


def smoke(exe):
    for i, f in enumerate(FUNCTIONS):
        d, m = DIMS[i%2], METHODS[i%4]
        rows = run(exe, "", d, 139, m, f, True)
        audit(d, m, rows, f, True)
    # This formerly overflowed when unbounded steps grew on a clipped plateau.
    audit(20, "cma", run(exe, "", 20, 140, "cma", "schwefel"), "schwefel", False)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path, nargs="?")
    parser.add_argument("--summary", type=Path)
    parser.add_argument("--smoke")
    args = parser.parse_args()
    if args.smoke:
        smoke(args.smoke)
    elif args.folder:
        summary, pairs = report(load(args.folder))
        for filename, records in (("summary.csv", summary), ("pairs.csv", pairs)):
            if args.summary:
                write(args.summary/filename, records)
            else:
                require(read(args.folder/filename) ==
                        [{k: str(v) for k, v in r.items()} for r in records], filename)
        print("D budget method hits mean_rank")
        for d, (unit, limit), m in product(DIMS, MARKS, METHODS):
            group = [r for r in summary if (r["dim"], r["unit"], r["limit"], r["method"])
                     == (d, unit, limit, m)]
            print(d, limit, unit, m, sum(r["hits"] for r in group),
                  round(mean(r["mean_rank"] for r in group), 3))
    else:
        parser.error("supply a folder or --smoke executable")
