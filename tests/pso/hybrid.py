"""Compare neighbourhoods, restart triggers and coordinate refinement."""
import argparse
from concurrent.futures import ThreadPoolExecutor
from itertools import product
from pathlib import Path
import subprocess

from boundaries import BUDGETS, PROFILES
from compare import require
from extended import FUNCTIONS, read, save
from diversity import FIELDS

VARIANTS = list(product(("global", "ring", "grid"), ("collapse", "slow", "flat"),
                        ("none", "coordinate")))
COLUMNS = ["probes", "gains"] + FIELDS


def cases(holdout=None):
    if holdout:
        return product(FUNCTIONS, (10, 20), range(10, 30), holdout)
    return product(FUNCTIONS, (10, 20), range(30, 60), VARIANTS)


def finalists(rows):
    hits = dict.fromkeys(VARIANTS, 0)
    for r in rows:
        if int(r["evaluations"]) == BUDGETS[-1]:
            hits[r["topology"], r["trigger"], r["search"]] += int(r["hits"])
    # Grid order breaks ties. If the control wins, compare with the runner-up.
    return [VARIANTS[0], max(VARIANTS[1:], key=hits.get)]


def run(exe, case):
    f, d, seed, (topology, trigger, search) = case
    args = [exe, "pso", f, str(d), str(seed), "--long",
            *map(str, PROFILES["selected"]), "reflect", "restart", topology, trigger, search]
    lines = subprocess.check_output(args, timeout=90, text=True).splitlines()
    require(len(lines) == len(BUDGETS), "missing checkpoint")
    rows = []
    for n, line in zip(BUDGETS, lines):
        fields = line.split(",")
        require(len(fields) == len(COLUMNS) and int(fields[2]) == n, "invalid checkpoint")
        rows.append(dict(function=f, dim=d, seed=seed, topology=topology,
                         trigger=trigger, search=search,
                         **dict(zip(COLUMNS, fields))))
    return rows


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("exe")
    parser.add_argument("out", type=Path)
    parser.add_argument("--jobs", type=int, default=1)
    parser.add_argument("--holdout", action="store_true")
    args = parser.parse_args()
    pair = None
    if args.holdout:
        pair = finalists(read(args.out / "summary.csv"))
        print(pair, flush=True)
    else:
        args.out.mkdir()
    results = []
    with ThreadPoolExecutor(args.jobs) as pool:
        for batch in pool.map(lambda case: run(args.exe, case), cases(pair)):
            results.extend(batch)
            if len(results) % 540 == 0:
                print(len(results), flush=True)
    save(args.out / ("holdout.csv.gz" if pair else "runs.csv.gz"), results)
