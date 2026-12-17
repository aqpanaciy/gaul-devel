"""Compare public PSO with the local prototype or the archived GCC trials."""
import argparse
from concurrent.futures import ThreadPoolExecutor
from itertools import product
from pathlib import Path
import subprocess

from boundaries import BUDGETS, PROFILES, TASKS, run
from compare import require
from extended import read

VARIANTS = tuple(product(PROFILES, ("stop", "reflect")))


def key(row):
    return (row["function"], int(row["dim"]), int(row["seed"]),
            (row["profile"], row["policy"]), int(row["evaluations"]))


def replay(exe, case, archive):
    f, d, seed, (profile, policy) = case
    command = [exe, "--api-boundaries", f, str(d), str(seed), profile, policy]
    lines = subprocess.check_output(command, text=True, timeout=120).splitlines()
    require(len(lines) == len(BUDGETS), str(case))
    expected = ([archive[(*case, n)] for n in BUDGETS] if archive is not None
                else run(exe, case))
    for line, row in zip(lines, expected):
        n, start, error, hit, _, point = line.split(",")
        # The public API does not expose the prototype's axis repair counter.
        for field, value in (("evaluations", n), ("initial", start), ("error", error),
                             ("first_hit", hit), ("point", point)):
            require(str(row[field]) == value, f"{case} at {n}: {field} differs")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("exe")
    parser.add_argument("--archive", type=Path)
    parser.add_argument("--jobs", type=int, default=1)
    args = parser.parse_args()
    archive = None
    if args.archive:
        rows = [r for r in read(args.archive) if (r["profile"], r["policy"]) in VARIANTS]
        archive = {key(r): r for r in rows}
        cases = list(product(TASKS, (10, 20), range(30, 60), VARIANTS))
        require(len(archive) == len(rows) == len(cases)*len(BUDGETS), "archive coverage")
    else:
        cases = list(product(("nearbox", "face"), (10,), (30,), VARIANTS))
    with ThreadPoolExecutor(args.jobs) as pool:
        list(pool.map(lambda case: replay(args.exe, case, archive), cases))
    print(len(cases), "runs matched at", len(BUDGETS), "checkpoints each")
