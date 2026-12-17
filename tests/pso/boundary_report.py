"""Verify PSO boundary trials and compare policies within each profile."""
import argparse
from itertools import product
import math
from pathlib import Path
from statistics import median

from boundaries import BUDGETS, PROFILES, TASKS, VARIANTS, cases, run
from compare import TARGET, require, write
from extended import BASE, FUNCTIONS, read, solve
from extended_report import objective


def score(f, x):
    if f == "nearbox":
        return sum((v - (-4.95 if j % 2 else 4.95))**2 for j, v in enumerate(x))
    if f == "face":
        return sum((v - ((-5 if j % 2 else 5) if j < len(x)//2 else 0))**2
                   for j, v in enumerate(x))
    return objective(f, x)


def validate(rows):
    initial = float(rows[0]["initial"])
    previous, repairs, count, hit = initial, 0, 0, 0
    for n, r in zip(BUDGETS, rows):
        d = int(r["dim"])
        x = list(map(float, r["point"].split()))
        error = float(r["error"])
        changes = int(r["repairs"])
        first = int(r["first_hit"])
        require(int(r["evaluations"]) == n and float(r["initial"]) == initial, "budget")
        require(len(x) == d and all(-5 <= v <= 5 for v in x), "outside box")
        require(math.isclose(score(r["function"], x), error, rel_tol=1e-10,
                             abs_tol=1e-14), "wrong objective")
        require(0 <= error <= previous and 0 <= changes-repairs <= d*(n-count), "prefix")
        require(0 <= first <= n and (error <= TARGET) == bool(first), "target")
        require(first == hit or (not hit and first > count), "first hit changed")
        previous, repairs, count, hit = error, changes, n, first


def match(r, reference):
    for k in ("initial", "error", "first_hit", "point"):
        require(r[k] == reference[k], "different 20k result for " + k)


def load(folder, archive):
    old = {(r["function"], int(r["dim"]), int(r["seed"]), r["method"]): r
           for r in read(archive)}
    data, starts = {}, {}
    for r in read(folder / "runs.csv.gz"):
        k = (r["function"], int(r["dim"]), int(r["seed"]), (r["profile"], r["policy"]),
             int(r["evaluations"]))
        require(k not in data, "duplicate")
        data[k] = r
    require(len(data) == len(list(cases()))*len(BUDGETS), "coverage")
    for f, d, seed, variant in cases():
        profile, policy = variant
        rows = [data[f, d, seed, variant, n] for n in BUDGETS]
        validate(rows)
        start = rows[0]["initial"]
        family = f, d, seed, PROFILES.get(profile, BASE)[0]
        require(starts.setdefault(family, start) == start, "unpaired initialisation")
        if f in FUNCTIONS and policy == "stop":
            method = "pso" if profile == "original" else profile
            match(rows[0], old.pop((f, d, seed, method)))
    require(not old, "unmatched archive")
    return data


def aggregate(data):
    for n, f, d, variant in product(BUDGETS, TASKS, (10, 20), VARIANTS):
        profile, policy = variant
        rows = [data[f, d, s, variant, n] for s in range(30, 60)]
        values = [float(r["error"]) for r in rows]
        baseline = [float(data[f, d, s, (profile, "stop"), n]["error"]) for s in range(30, 60)]
        early = [float(data[f, d, s, variant, BUDGETS[0]]["error"]) for s in range(30, 60)]
        best = [float(data[f, d, s, ("best", "stop"), n]["error"]) for s in range(30, 60)]
        walls = [sum(abs(float(x)) == 5 for x in r["point"].split()) for r in rows]
        yield dict(evaluations=n, function=f, dim=d, profile=profile, policy=policy,
                   hits=sum(v <= TARGET for v in values), median_error=median(values),
                   points_on_wall=sum(w > 0 for w in walls),
                   median_wall_coordinates=median(walls),
                   median_repairs=median(int(r["repairs"]) for r in rows),
                   wins=sum(a < b for a, b in zip(values, baseline)),
                   losses=sum(a > b for a, b in zip(values, baseline)),
                   wins_vs_best=sum(a < b for a, b in zip(values, best)),
                   losses_vs_best=sum(a > b for a, b in zip(values, best)),
                   improved_since_20k=sum(a < b for a, b in zip(values, early)))


def smoke(exe):
    for variant in VARIANTS:
        profile, policy = variant
        for f in ("nearbox", "face"):
            rows = run(exe, (f, 10, 30, variant))
            validate(rows)
            require(int(rows[0]["repairs"]) > 0, "inactive policy")
            if policy == "stop":
                engine = "pso" if profile in PROFILES else profile
                fixed, = solve(exe, engine, PROFILES.get(profile, BASE), f, 10, 30)
                match(rows[0], fixed)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path, nargs="?")
    parser.add_argument("--archive", type=Path, default=Path("docs/pso/extended/fixed.csv.gz"))
    parser.add_argument("--summary", type=Path)
    parser.add_argument("--smoke")
    args = parser.parse_args()
    if args.smoke:
        smoke(args.smoke)
    elif args.folder:
        results = list(aggregate(load(args.folder, args.archive)))
        if args.summary:
            write(args.summary, results)
        else:
            require(read(args.folder / "summary.csv") ==
                    [{k: str(v) for k, v in r.items()} for r in results], "summary")
        for profile, policy in VARIANTS:
            block = [r for r in results if (r["profile"], r["policy"]) == (profile, policy)]
            print(profile, policy, "hits (six functions / two boundary probes)")
            for n in BUDGETS:
                subset = [r for r in block if r["evaluations"] == n]
                print(n, *(sum(r["hits"] for r in subset if (r["function"] in FUNCTIONS) == core)
                           for core in (True, False)))
    else:
        parser.error("supply a folder or --smoke executable")
