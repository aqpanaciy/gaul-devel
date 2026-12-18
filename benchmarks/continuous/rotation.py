"""Measure JADE and SHADE sequentially on paired orthogonal transformations."""
import argparse
import csv
import hashlib
from itertools import product
import math
from pathlib import Path
import random
import subprocess

from de_sweep import TASKS

METHODS = ("jade", "shade")
SEEDS = range(185390, 185398)
TASK_LIST = (*TASKS, "ellipsoid")
SIZES = (10, 20)
BUDGETS = ("50ms", "100ms", "100k")


def matrix(n, index):
    q = [[float(i == j) for j in range(n)] for i in range(n)]
    if index:
        # Even dimensions give determinant +1 after n Householder reflections.
        rng = random.Random(644000 + 10*n + index)
        for k in range(n):
            v = [rng.gauss(0, 1) for _ in range(n-k)]
            v[0] -= math.hypot(*v)
            norm = math.hypot(*v)
            if not norm:
                v[0] = norm = 1.0
            v = [x/norm for x in v]
            for row in q:
                dot = math.fsum(x*y for x, y in zip(v, row[k:]))
                for j, x in enumerate(v, k):
                    row[j] -= 2*x*dot
    return "\n".join(" ".join(map(str, row)) for row in q) + "\n"


def load_matrix(directory, n, index):
    if directory is None:
        return matrix(n, index)
    path = directory / f"q{n}-{index}.txt"
    data = path.read_bytes()
    sums = dict(line.split("  ")[::-1] for line in (directory / "SHA256SUMS").read_text().splitlines())
    if hashlib.sha256(data).hexdigest() != sums[path.name] or len(data.split()) != n*n:
        raise ValueError(f"Invalid matrix: {path}")
    return data.decode("ascii")


def run(worker, task, n, seed, method, q):
    lines = subprocess.check_output([worker, task, str(n), str(seed), method, "rotated"],
                                    input=q, text=True).splitlines()
    initial, *points = lines
    if len(initial.split()) != 100 or len(points) != 3:
        raise ValueError(lines)
    data = dict(initial=hashlib.sha256(initial.encode()).hexdigest())
    for key, line in zip(BUDGETS, points):
        count, value, first, seconds = line.split()
        calls, error, hit, elapsed = int(count), float(value), int(first), float(seconds)
        if not (0 < calls and calls % 100 == 0 and math.isfinite(error) and error >= 0
                and 0 <= hit <= calls and bool(hit) == (error <= 1e-6)
                and 0 < elapsed and (calls == 100000 if key == "100k"
                                     else elapsed <= int(key[:-2])/1000)):
            raise ValueError((key, line))
        data.update({key+"_calls": calls, key+"_error": error, key+"_hit": hit,
                     key+"_seconds": elapsed})
    return data


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("worker", type=Path)
    parser.add_argument("out", type=Path)
    parser.add_argument("--matrices", type=Path, help="reuse checksummed study matrices")
    args = parser.parse_args()
    args.out.mkdir(parents=True)
    matrices = {}
    for n, index in product(SIZES, range(4)):
        q = matrices[n, index] = load_matrix(args.matrices, n, index)
        (args.out / f"q{n}-{index}.txt").write_bytes(q.encode())
    for method in METHODS:
        run(args.worker, "rastrigin", 20, 185399, method, matrices[20, 1])
    cases = list(product(TASK_LIST, SIZES, range(4), SEEDS))
    rng = random.Random(644)
    starts, fixed = {}, {}
    with (args.out / "timing.csv").open("x", newline="") as out:
        writer = None
        for rep in range(3):
            rng.shuffle(cases)
            for task, n, index, seed in cases:
                methods = METHODS[::-1] if (seed + rep + index) % 2 else METHODS
                for pos, method in enumerate(methods):
                    data = run(args.worker, task, n, seed, method, matrices[n, index])
                    key = task, n, seed
                    if starts.setdefault(key, data["initial"]) != data["initial"]:
                        raise ValueError(f"Unpaired initialization: {key}")
                    key = task, n, seed, index, method
                    score = data["100k_error"], data["100k_hit"]
                    if fixed.setdefault(key, score) != score:
                        raise ValueError(f"Failed replay: {key}")
                    row = dict(task=task, n=n, rotation=index, seed=seed, method=method,
                               repeat=rep, position=pos, **data)
                    if writer is None:
                        writer = csv.DictWriter(out, fieldnames=row, lineterminator="\n")
                        writer.writeheader()
                    writer.writerow(row)
            out.flush()
            print("Pass", rep+1, "complete", flush=True)


if __name__ == "__main__":
    main()
