"""Run the paired adaptive DE study and audit fixed profiles against GAUL."""
import argparse
from concurrent.futures import ThreadPoolExecutor
import hashlib
from itertools import product
import json
import os
from pathlib import Path
from statistics import median
import subprocess

from de_sweep import BASE, CHECK, FOLLOWUP, ROSEN, TASKS, TUNE, stats
from study import ROOT, save

FIXED = dict(base=BASE, grid=(.35, .1), rosen=ROSEN, center=(.5, .5))
METHODS = [*FIXED, "jde", "jade-rand", "shade-rand", "fixed-top", "fixed-var", "jade", "shade"]
SEEDS = range(185370, 185390)
SIZES = (10, 20)
CHECKPOINTS = (1, 99, 499, 999)


def verify(worker, task, n, seed, method, initial, curve, result):
    f, cr = FIXED[method]
    lines = subprocess.check_output(
        [worker, str(n), "100000", str(seed), "builtin", "fixed", task, "de", str(f), str(cr)],
        env=dict(os.environ, OMP_NUM_THREADS="1"), text=True).splitlines()
    history = [line.split()[2:5:2] for line in lines if line.startswith("event generation ")]
    calls, best, loose, medium, strict, repairs = result
    if (f"population initial 100 {initial}" not in lines or
            history[1:] != curve or history[-1] != [calls, best] or
            f"targets {loose} {medium} {repairs}" not in lines or
            lines[-1].split()[:3] != ["end", calls, strict] or not lines[-1].endswith(" budget")):
        raise ValueError(f"GAUL mismatch: {task} {n} {seed} {method}")


def measure(args, case):
    task, n, seed, method = case
    raw = subprocess.check_output([args.adaptive, task, str(n), str(seed), method], text=True)
    initial, *trace, result = raw.splitlines()
    result = result.split()
    calls, error, loose, medium, strict, repairs = result
    if calls != "100000" or len(trace) != 999 or len(initial.split()) != 100:
        raise ValueError(case)
    curve = []
    means = {}
    best = float("inf")
    for g, line in enumerate(trace, 1):
        count, value, f, cr, wins = line.split()
        if not (int(count) == 100*(g+1) and 0 <= float(value) <= best and
                0 < float(f) <= 1 and 0 <= float(cr) <= 1 and 0 <= int(wins) <= 100):
            raise ValueError((case, line))
        best = float(value)
        curve.append([count, value])
        if g in CHECKPOINTS:
            means[f"f{g}"] = float(f)
            means[f"cr{g}"] = float(cr)
    if method in FIXED:
        verify(args.worker, task, n, seed, method, initial, curve, result)
    hits = [int(x) for x in (loose, medium, strict)]
    if (best != float(error) or sorted(x or 100001 for x in hits) != [x or 100001 for x in hits]
            or any(not 0 <= h <= 100000 or bool(h) != (best <= t)
                   for h, t in zip(hits, (.01, .0001, .000001)))):
        raise ValueError(case)
    return dict(task=task, n=n, seed=seed, method=method,
                initial=hashlib.sha256(initial.encode()).hexdigest(),
                trace=hashlib.sha256(raw.encode()).hexdigest(), error=best,
                loose=hits[0], medium=hits[1], strict=hits[2], repairs=int(repairs), **means)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("adaptive", type=Path)
    parser.add_argument("worker", type=Path)
    parser.add_argument("out", type=Path, nargs="?")
    parser.add_argument("--jobs", type=int, default=1)
    parser.add_argument("--smoke", action="store_true")
    args = parser.parse_args()
    if not args.smoke and args.out is None:
        parser.error("provide a fresh output directory")
    seeds = SEEDS[:1] if args.smoke else SEEDS
    tasks = ("rosenbrock",) if args.smoke else TASKS
    matrix = json.loads((ROOT / "docs/benchmark/0.1853/matrix.json").read_bytes())
    reserved = {seed for p in matrix["profiles"].values() for seed in p["seeds"]}
    if set(seeds).intersection(reserved.union(TUNE, CHECK, FOLLOWUP)):
        raise ValueError("Overlapping seeds")
    cases = product(tasks, SIZES, seeds, METHODS)
    with ThreadPoolExecutor(max_workers=args.jobs) as pool:
        rows = list(pool.map(lambda case: measure(args, case), cases))
    paired = {}
    for r in rows:
        key = r["task"], r["n"], r["seed"]
        if paired.setdefault(key, r["initial"]) != r["initial"]:
            raise ValueError(key)
        if r["method"] in ("jde", "jade", "shade", "jade-rand", "shade-rand"):
            if any(r[k+"1"] == r[k+"999"] for k in ("f", "cr")):
                raise ValueError(f"Static proposal means: {key}")
    cells, summary = [], []
    for method in METHODS:
        group = [r for r in rows if r["method"] == method]
        summary.append(dict(method=method, **stats(group)))
        for task, n in product(tasks, SIZES):
            batch = [r for r in group if (r["task"], r["n"]) == (task, n)]
            cells.append(dict(task=task, n=n, method=method, **stats(batch),
                              median_error=median(r["error"] for r in batch),
                              **{f"{k}{g}": median(r[f"{k}{g}"] for r in batch)
                                 for g in CHECKPOINTS for k in ("f", "cr")}))
    if args.out is None:
        return
    args.out.mkdir(parents=True)
    for name, table in (("runs", rows), ("cells", cells), ("summary", summary)):
        save(args.out / (name + ".csv"), table)
    with (args.out / "SHA256SUMS").open("x", newline="") as out:
        for path in sorted(args.out.glob("*.csv")):
            print(hashlib.sha256(path.read_bytes()).hexdigest(), path.name, sep="  ", file=out)


if __name__ == "__main__":
    main()
