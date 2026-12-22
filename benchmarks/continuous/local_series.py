"""Collect standalone GAUL local-search blocks for the 0.1853 Research seeds."""
import argparse
from concurrent.futures import ThreadPoolExecutor
import csv
import gzip
import hashlib
from itertools import product
import json
import os
from pathlib import Path
import platform
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[2]
TASKS = ("sphere", "rosenbrock", "rastrigin", "ackley")
SIZES = (2, 5, 10, 20)
SEEDS = range(185400, 185500)
LOCAL = ("simplex", "hill")
BUDGET = 100000
BLOCK = 10000
BASE = ROOT/"docs/benchmark/0.1853/acceptance/input.tar.gz"


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def cases():
    return product(TASKS, SIZES, SEEDS, LOCAL)


def collect(worker, case, block):
    task, n, seed, method = case
    cmd = [worker, task, str(n), method, str(seed), str(BUDGET)]
    if block == BUDGET:
        cmd.append("--single")
    pool, *lines = subprocess.check_output(cmd, text=True, timeout=120).splitlines()
    points = pool.split()
    if len(points) != 100 or len(lines) != BUDGET//block:
        raise ValueError(case)
    digest = hashlib.sha256(pool.encode()).hexdigest()
    rows = []
    for i, line in enumerate(lines):
        tag, calls, skipped, loose, medium, strict, score, point = line.split()
        if tag != "block" or int(calls) != block:
            raise ValueError((case, line))
        rows.append(dict(task=task, n=n, seed=seed, method=method, pool=digest,
                         block=i, start=points[i], calls=calls, skipped=skipped,
                         hit_1e_2=loose, hit_1e_4=medium, hit_1e_6=strict,
                         best=score, point=point))
    return rows


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("worker", type=Path)
    parser.add_argument("out", type=Path)
    parser.add_argument("--jobs", type=int, default=1)
    parser.add_argument("--single", action="store_true")
    args = parser.parse_args()
    block = BUDGET if args.single else BLOCK
    worker = args.worker.resolve(strict=True)
    args.out.mkdir(parents=True)
    os.environ["OMP_NUM_THREADS"] = "1"
    path = args.out/"blocks.csv"
    with path.open("x", newline="") as stream, ThreadPoolExecutor(args.jobs) as pool:
        for i, rows in enumerate(pool.map(lambda key: collect(worker, key, block), cases()), 1):
            if i == 1:
                writer = csv.DictWriter(stream, fieldnames=rows[0], lineterminator="\n")
                writer.writeheader()
            writer.writerows(rows)
            if i % 200 == 0:
                print(i, flush=True)
    compressed = args.out/"blocks.csv.gz"
    compressed.write_bytes(gzip.compress(path.read_bytes(), mtime=0))
    manifest = dict(schema="gaul-local-v1", budget=BUDGET, block=block,
                    seeds=[SEEDS.start, SEEDS.stop-1], jobs=args.jobs, threads=1,
                    platform=platform.platform(), python=sys.version.split()[0],
                    worker=sha(worker), inputs=sha(BASE), blocks=sha(path))
    (args.out/"manifest.json").write_bytes((json.dumps(manifest, indent=2)+"\n").encode())


if __name__ == "__main__":
    main()
