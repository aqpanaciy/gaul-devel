"""Verify the frozen paired design, show conditional effects and replay a subset."""
import argparse
import csv
import hashlib
from itertools import product
import math
from pathlib import Path
from statistics import median

from coupled import FIELDS, FRAMES, LOCAL, MODES, SEEDS, SIZES, TASKS, check_matrix, run


def load(folder):
    names = {f"q{d}-{f}.txt" for d, f in product(SIZES, FRAMES)} | {"runs.csv"}
    expected = {name: hashlib.sha256((folder/name).read_bytes()).hexdigest() for name in names}
    if sorted((folder/"SHA256SUMS").read_text().splitlines()) != sorted(
            f"{digest}  {name}" for name, digest in expected.items()):
        raise ValueError("Invalid archive checksums")
    frames = {(d, f): (folder/f"q{d}-{f}.txt").read_text() for d, f in product(SIZES, FRAMES)}
    print("Maximum orthogonality defect", max(check_matrix(q, d) for (d, _), q in frames.items()))
    rows, starts = {}, {}
    with (folder/"runs.csv").open(newline="") as stream:
        reader = csv.reader(stream)
        if next(reader) != FIELDS:
            raise ValueError("Unexpected columns")
        for task, d, f, seed, mode, local, initial, error, *counts in reader:
            case = task, int(d), int(f), int(seed)
            key = *case, mode, local
            start, value = float(initial), float(error)
            hit, calls, spent, resets, probes, accepted = map(int, counts)
            if (key in rows or not 0 <= value <= start or not math.isfinite(start)
                    or starts.setdefault(case, start) != start
                    or calls != 100000 or spent != (0 if local == "none" else 20000)
                    or not 0 <= hit <= calls or bool(hit) != (value <= 1e-6)
                    or not 0 <= resets <= calls//10000 or (mode == "none" and resets)
                    or not 0 <= accepted <= probes <= calls-spent
                    or (mode != "jump" and probes)
                    or (mode == "jump" and not max(0, (resets-1)*2000) <= probes <= resets*2000)):
                raise ValueError(key)
            rows[key] = (initial, error, *counts)
    if rows.keys() != set(product(TASKS, SIZES, FRAMES, SEEDS, MODES, LOCAL)):
        raise ValueError("Incomplete paired design")
    return rows, frames


def compare(candidate, baseline):
    changes = [b-a for a, b in zip(candidate, baseline)]
    wins = sum(d > 1e-10 for d in changes)
    losses = sum(d < -1e-10 for d in changes)
    return f"{wins}/{losses}/{len(changes)-wins-losses}"


def report(rows):
    print("Task D frame restart local median hits vs plain / drop local / drop restart (W/L/T)")
    for task, d, frames in product(TASKS, SIZES, (FRAMES[:1], FRAMES[1:])):
        cases = list(product(frames, SEEDS))
        errors = {(m, l): [float(rows[task, d, f, s, m, l][1]) for f, s in cases]
                  for m, l in product(MODES, LOCAL)}
        for (m, l), values in errors.items():
            print(task, d, "rot" if frames[0] else "axis", m, l, f"{median(values):.6g}",
                  sum(x <= 1e-6 for x in values), compare(values, errors["none", "none"]),
                  compare(values, errors[m, "none"]), compare(values, errors["none", l]))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path)
    parser.add_argument("--replay", type=Path, help="exact replay with the original build")
    parser.add_argument("--smoke", type=Path, help="repeat a paired case on this build")
    args = parser.parse_args()
    records, matrices = load(args.folder)
    if args.smoke:
        key = ("rastrigin", 20, FRAMES[1], SEEDS[0])
        q = matrices[key[1:3]]
        first = run(args.smoke.resolve(), key, q)
        if first != run(args.smoke.resolve(), key, q) or len({r[6] for r in first}) != 1:
            raise ValueError("Unpaired or non-reproducible starting case")
        for row in first:
            if len(row) != len(FIELDS) or int(row[10]) != (0 if row[5] == "none" else 20000):
                raise ValueError(row)
    else:
        report(records)
    if args.replay:
        for task, d in product(TASKS, SIZES):
            key = task, d, FRAMES[1], SEEDS[0]
            for row in run(args.replay.resolve(), key, matrices[d, key[2]]):
                if records[row[:6]] != row[6:]:
                    raise ValueError(row)
        print("54 run records matched")
