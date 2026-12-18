"""Select one DE profile on a grid, then check it on fresh paired seeds."""
import argparse
from concurrent.futures import ThreadPoolExecutor
from itertools import product
import json
from pathlib import Path
from statistics import median

from study import ROOT, measure, save

BASE = (0.8, 0.9)
GRID = list(product((0.35, 0.5, 0.65, 0.8), (0.1, 0.3, 0.6, 0.9)))
TUNE = range(185320, 185330)
CHECK = range(185330, 185350)
FOLLOWUP = range(185350, 185370)
ROSEN = (0.5, 0.9)
TASKS = ("sphere", "rosenbrock", "rastrigin", "ackley")


def stats(rows):
    return dict(trials=len(rows), strict=sum(bool(r["strict"]) for r in rows),
                medium=sum(bool(r["medium"]) for r in rows),
                loose=sum(bool(r["loose"]) for r in rows),
                cost=sum(int(r["strict"] or 100000) for r in rows),
                repairs=sum(int(r["repairs"]) for r in rows))


def rank(row):
    return (-row["strict"], -row["medium"], -row["loose"], row["cost"],
            row["weight"], row["cr"])


def series(args, label, sizes, seeds, profiles, tasks=TASKS):
    def one(case):
        task, n, seed, params = case
        row = measure(args, (task, n, seed, "de"), parameters=params)
        return dict(row, weight=params[0], cr=params[1])

    cases = product(tasks, sizes, seeds, profiles)
    with ThreadPoolExecutor(max_workers=args.jobs) as pool:
        rows = list(pool.map(one, cases))
    initial = {}
    groups = {}
    for row in rows:
        instance = row["task"], row["n"], row["seed"]
        if not row["initial"] or initial.setdefault(instance, row["initial"]) != row["initial"]:
            raise ValueError(f"Unpaired trial: {instance}")
        key = row["weight"], row["cr"]
        groups.setdefault(key, []).append(row)
    summary = [dict(weight=f, cr=cr, **stats(group)) for (f, cr), group in groups.items()]
    save(args.out / (label + "-runs.csv"), rows)
    save(args.out / (label + "-summary.csv"), summary)
    cells = []
    for (f, cr), group in groups.items():
        for task, n in product(tasks, sizes):
            batch = [r for r in group if (r["task"], r["n"]) == (task, n)]
            cells.append(dict(task=task, n=n, weight=f, cr=cr,
                              median_error=median(r["error"] for r in batch), **stats(batch)))
    save(args.out / (label + "-cells.csv"), cells)
    return min(summary, key=rank)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("worker", type=Path)
    parser.add_argument("out", type=Path)
    parser.add_argument("--jobs", type=int, default=1)
    parser.add_argument("--rosenbrock", action="store_true",
                        help="run the separate preselected Rosenbrock follow-up")
    args = parser.parse_args()
    matrix = json.loads((ROOT / "docs/benchmark/0.1853/matrix.json").read_bytes())
    reserved = {seed for p in matrix["profiles"].values() for seed in p["seeds"]}
    for seeds in (TUNE, CHECK, FOLLOWUP):
        if reserved.intersection(seeds):
            raise ValueError("Overlapping seeds")
        reserved.update(seeds)
    args.out.mkdir(parents=True)
    if args.rosenbrock:
        profiles = [BASE, (0.35, 0.1), ROSEN]
        plan = dict(profiles=profiles, seeds=list(FOLLOWUP), task="rosenbrock",
                    sizes=[2, 5, 10, 20], budget=100000)
        (args.out / "followup.json").write_bytes((json.dumps(plan, indent=2) + "\n").encode())
        series(args, "rosen", plan["sizes"], FOLLOWUP, profiles, ("rosenbrock",))
        return
    plan = dict(grid=GRID, baseline=BASE, tune=list(TUNE), check=list(CHECK),
                tasks=TASKS, tuning_sizes=[10, 20], check_sizes=[2, 5, 10, 20],
                budget=100000, order=["-strict", "-medium", "-loose", "cost", "weight", "cr"])
    (args.out / "design.json").write_bytes((json.dumps(plan, indent=2) + "\n").encode())
    best = series(args, "grid", plan["tuning_sizes"], TUNE, GRID)
    selected = best["weight"], best["cr"]
    print("Selected", selected, flush=True)
    profiles = [BASE] if selected == BASE else [BASE, selected]
    series(args, "check", plan["check_sizes"], CHECK, profiles)


if __name__ == "__main__":
    main()
