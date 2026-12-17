"""Paired single-process trials on fresh dense rotations of the ellipsoid."""
import argparse
from itertools import product
from math import sqrt
from pathlib import Path
from random import Random
import subprocess

from compare import require
from extended import save

DIMS = (20, 40)
ROTATIONS = range(1701, 1706)
SEEDS = range(130, 136)
METHODS = ("hill", "pso-hill", "hybrid", "cma")
REPEATS = range(3)
CALLS = (50000, 100000, 200000, 500000)
MS = (25, 100, 250, 500)
MARKS = [("calls", n) for n in CALLS] + [("ms", n) for n in MS]
FIELDS = "initial hit hit_time hill simplex calls elapsed error point".split()


def rotation(d, seed):
    # A product of D Householder reflections is a proper rotation for even D.
    rng = Random(10000*d+seed)
    matrix = [[float(i == j) for j in range(d)] for i in range(d)]
    for _ in range(d):
        x = [rng.gauss(0, 1) for _ in range(d)]
        norm = sqrt(sum(a*a for a in x))
        x = [a/norm for a in x]
        for row in matrix:
            k = 2*sum(a*b for a, b in zip(x, row))
            for j in range(d):
                row[j] -= k*x[j]
    return " ".join(str(a) for row in matrix for a in row)


def run(exe, matrix, d, seed, method, function=None, time_only=False, policy=None):
    args = [exe, "--race", method, str(d), str(seed)]
    if function:
        args.append(function)
    if policy is not None:
        args[1] = "--restart"
        args.append(str(policy))
    if time_only:
        args.append("--time-only")
    marks = MARKS[4:] if time_only else MARKS
    fields = ["lifts", "caps", *FIELDS] if function else FIELDS
    if policy is not None:
        fields = ["resets", "jumps", "gains", *fields]
    lines = subprocess.check_output(args, input=matrix+"\n", timeout=120, text=True).splitlines()
    require(len(lines) == len(marks), "missing checkpoint")
    rows = []
    for line, (unit, limit) in zip(lines, marks):
        values = line.split(",")
        require(len(values) == len(fields), "output format")
        rows.append(dict(unit=unit, limit=limit, **dict(zip(fields, values))))
    return rows


def schedule():
    rng = Random(1852)
    for rep in REPEATS:
        cases = list(product(DIMS, ROTATIONS, SEEDS))
        rng.shuffle(cases)
        for d, rot, seed in cases:
            methods = list(METHODS)
            rng.shuffle(methods)
            for method in methods:
                yield rep, d, rot, seed, method


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("exe")
    parser.add_argument("out", type=Path)
    args = parser.parse_args()
    args.out.mkdir()
    matrices = {(d, r): rotation(d, r) for d, r in product(DIMS, ROTATIONS)}
    save(args.out / "rotations.csv.gz", [dict(dim=d, rotation=r, matrix=m)
                                        for (d, r), m in matrices.items()])
    for method in METHODS:
        run(args.exe, rotation(20, 1700), 20, 136, method)
    rows = []
    for index, (rep, d, rot, seed, method) in enumerate(schedule(), 1):
        for row in run(args.exe, matrices[d, rot], d, seed, method):
            rows.append(dict(rep=rep, dim=d, rotation=rot, seed=seed, method=method, **row))
        if index % 20 == 0:
            print(index, flush=True)
    save(args.out / "runs.csv.gz", rows)
