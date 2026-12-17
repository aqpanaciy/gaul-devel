"""Factorial PSO comparison using common random numbers and equal evaluation counts."""
import argparse
from concurrent.futures import ThreadPoolExecutor
from itertools import product
from pathlib import Path
import subprocess

from boundaries import BUDGETS, PROFILES, TASKS
from compare import require
from extended import save

MODES = ("fixed", "adaptive", "restart", "both")
FIELDS = ("evaluations initial error first_hit repairs spread inertia events resets "
          "first_event event_error event_spread next_spread point").split()


def cases():
    return product(TASKS, (10, 20), range(30, 60), PROFILES, MODES)


def run(exe, case):
    f, d, seed, profile, mode = case
    args = [exe, "pso", f, str(d), str(seed), "--long",
            *map(str, PROFILES[profile]), "reflect", mode]
    lines = subprocess.check_output(args, timeout=90, text=True).splitlines()
    require(len(lines) == len(BUDGETS), "missing checkpoint")
    rows = []
    for n, line in zip(BUDGETS, lines):
        fields = line.split(",")
        require(len(fields) == len(FIELDS) and int(fields[0]) == n, "invalid checkpoint")
        rows.append(dict(function=f, dim=d, seed=seed, profile=profile, mode=mode,
                         **dict(zip(FIELDS, fields))))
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
            if len(results) % 720 == 0:
                print(len(results), flush=True)
    save(args.out / "runs.csv.gz", results)
