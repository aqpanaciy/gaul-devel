"""Generate and validate the 8.4 paired study outside Benchmark Suite v1."""
import argparse
from concurrent.futures import ThreadPoolExecutor
import csv
import hashlib
from itertools import product
import math
from pathlib import Path
import sys
import subprocess

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "benchmarks/continuous"))
from rotation import matrix

TASKS = ("rosenbrock", "ellipsoid", "rastrigin")
SIZES = (20, 40)
FRAMES = (0, 841, 842, 843)
SEEDS = range(84001, 84007)
MODES = ("none", "elite", "jump")
LOCAL = ("none", "hill", "simplex")
FIELDS = ("task,d,frame,seed,restart,local,initial,error,hit,calls,local_calls,"
          "restarts,probes,accepted").split(",")


def check_matrix(data, d):
    q = [list(map(float, row.split())) for row in data.splitlines()]
    if len(q) != d or any(len(row) != d or not all(map(math.isfinite, row)) for row in q):
        raise ValueError("Invalid rotation")
    defect = max(abs(math.fsum(x*y for x, y in zip(a, b)) - (i == j))
                 for i, a in enumerate(q) for j, b in enumerate(q))
    if defect >= 1e-12:
        raise ValueError("Nonorthogonal matrix")
    return defect


def run(worker, key, q):
    task, d, frame, seed = key
    data = f"{d} {TASKS.index(task)} {seed}\n" + q
    lines = subprocess.check_output([worker], input=data, text=True, timeout=180).splitlines()
    if len(lines) != 9:
        raise ValueError(key)
    return [(*key, mode, local, *line.split(","))
            for (mode, local), line in zip(product(MODES, LOCAL), lines)]


def generate(worker, out, jobs):
    out.mkdir(parents=True)
    matrices = {}
    for d, frame in product(SIZES, FRAMES):
        q = matrices[d, frame] = matrix(d, frame)
        check_matrix(q, d)
        (out / f"q{d}-{frame}.txt").write_bytes(q.encode("ascii"))

    def execute(key):
        return run(worker, key, matrices[key[1:3]])

    with ThreadPoolExecutor(jobs) as pool, (out / "runs.csv").open("x", newline="") as stream:
        writer = csv.writer(stream, lineterminator="\n")
        writer.writerow(FIELDS)
        for rows in pool.map(execute, product(TASKS, SIZES, FRAMES, SEEDS)):
            writer.writerows(rows)
    with (out / "SHA256SUMS").open("xb") as sums:
        for path in sorted([out / "runs.csv", *out.glob("q*.txt")]):
            digest = hashlib.sha256(path.read_bytes()).hexdigest()
            sums.write(f"{digest}  {path.name}\n".encode("ascii"))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("worker", type=Path)
    parser.add_argument("out", type=Path)
    parser.add_argument("--jobs", type=int, default=1)
    args = parser.parse_args()
    generate(args.worker.resolve(), args.out, args.jobs)
