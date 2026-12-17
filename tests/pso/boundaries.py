"""Run nested, equal-work comparisons with frozen PSO profiles."""
import argparse
from concurrent.futures import ThreadPoolExecutor
from itertools import product
from pathlib import Path
import subprocess

from compare import require
from extended import BASE, FUNCTIONS, save

PROFILES = {"original": BASE, "selected": (20, 2, 1, 5)}
POLICIES = ("stop", "keep", "reflect", "damp")
VARIANTS = list(product(PROFILES, POLICIES)) + [("de", "stop"), ("best", "stop")]
TASKS = FUNCTIONS + ("nearbox", "face")
BUDGETS = (20000, 100000, 200000)


def cases():
    return product(TASKS, (10, 20), range(30, 60), VARIANTS)


def run(exe, case):
    f, d, seed, (profile, policy) = case
    engine = "pso" if profile in PROFILES else profile
    args = [exe, engine, f, str(d), str(seed), "--long",
            *map(str, PROFILES.get(profile, BASE)), policy]
    lines = subprocess.check_output(args, timeout=90, text=True).splitlines()
    require(len(lines) == len(BUDGETS), "missing checkpoint")
    rows = []
    for n, line in zip(BUDGETS, lines):
        count, initial, error, hit, repairs, point = line.split(",")
        require(int(count) == n, "wrong budget")
        rows.append(dict(function=f, dim=d, seed=seed, profile=profile, policy=policy,
                         evaluations=n, initial=initial, error=error, first_hit=hit,
                         repairs=repairs, point=point))
    return rows


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("exe")
    parser.add_argument("out", type=Path)
    parser.add_argument("--jobs", type=int, default=1)
    args = parser.parse_args()
    args.out.mkdir()
    results = []
    with ThreadPoolExecutor(args.jobs) as pool:
        for batch in pool.map(lambda case: run(args.exe, case), cases()):
            results.extend(batch)
            if len(results) % 900 == 0:
                print(len(results), flush=True)
    save(args.out / "runs.csv.gz", results)
