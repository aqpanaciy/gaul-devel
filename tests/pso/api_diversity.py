"""Replay the partial restart study up to and including the first target hit."""
import argparse
from concurrent.futures import ThreadPoolExecutor
from itertools import product
from pathlib import Path
import subprocess

from boundaries import BUDGETS, PROFILES, TASKS
from compare import require, TARGET
from diversity import run
from extended import read


def replay(exe, case, archive):
    f, d, seed, profile = case
    command = [exe, "--api-diversity", f, str(d), str(seed), profile, "reflect"]
    lines = subprocess.check_output(command, text=True, timeout=120).splitlines()
    require(len(lines) == len(BUDGETS), str(case))
    expected = ([archive[(*case, n)] for n in BUDGETS] if archive is not None
                else run(exe, (*case, "restart")))
    size = PROFILES[profile][0]
    terminal = None
    for n, line, row in zip(BUDGETS, lines, expected):
        calls, start, error, hit, events, count, point = line.split(",")
        where = f"{case} at {n}"
        require(int(calls) == (int(row["first_hit"]) or n), where+" budget")
        require(hit == str(row["first_hit"]) and start == row["initial"], where+" trajectory")
        require(events == str(row["resets"]), where+" restart count")
        total = int(events)*(size//4)
        # A hit during the replacement sweep may leave pending slots.
        partial = int(hit) and ((int(hit)-1)//size)%100 == 1
        require(int(count) == total or (partial and total-size//4 < int(count) < total),
                where+" replacements")
        if int(hit):
            require(float(error) <= TARGET, where+" target")
            if terminal is None:
                terminal = line
            require(line == terminal, where+" changed terminal result")
        else:
            require(error == row["error"] and point == row["point"], where+" incumbent")
    return int(events), int(count), int(terminal is not None)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("exe")
    parser.add_argument("--archive", type=Path)
    parser.add_argument("--jobs", type=int, default=1)
    args = parser.parse_args()
    archive = None
    if args.archive:
        rows = [r for r in read(args.archive) if r["mode"] == "restart"]
        archive = {(r["function"], int(r["dim"]), int(r["seed"]), r["profile"],
                    int(r["evaluations"])): r for r in rows}
        cases = list(product(TASKS, (10, 20), range(30, 60), PROFILES))
        require(len(archive) == len(rows) == len(cases)*len(BUDGETS), "archive coverage")
    else:
        cases = list(product(("rastrigin", "shifted", "sphere"), (10,), (30,), PROFILES))
    with ThreadPoolExecutor(args.jobs) as pool:
        results = list(pool.map(lambda case: replay(args.exe, case, archive), cases))
    events, count, hits = map(sum, zip(*results))
    print(len(results), "runs,", events, "restarts,", count, "replacements,", hits, "hits")
