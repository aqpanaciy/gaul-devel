"""Run the six robustness checks for JADE and SHADE."""
import argparse
from concurrent.futures import ThreadPoolExecutor
import csv
import hashlib
from itertools import product
import os
from pathlib import Path
import random
import subprocess

from basis import METHODS, REF, SEEDS, TASKS
from rotation import load_matrix
from study import ROOT, save

RECOVERY = ROOT / "docs/benchmark/0.1853/de-recovery"
STEP = .0005
STEPS = (.00005, STEP, .002, .01)
NOISE = (0, 1e-8, 1e-6, 1e-4)
POLICIES = ("axes", "eigen", "hessian", "periodic", "auto")
SIZES = (20, 40, 80, 100)
FRESH = range(185516, 185519)


def design():
    for task, index, seed, method, policy in product(TASKS, range(4), SEEDS[:4], METHODS,
                                                    (*POLICIES, "refresh100")):
        yield task, 20, index, seed, method, policy, STEP, 0
    for index, seed, method, step, sigma in product(range(1, 4), SEEDS[:4], METHODS, STEPS, NOISE):
        yield "rastrigin", 20, index, seed, method, "hessian", step, sigma
    for index, seed, method, policy in product(range(1, 4), SEEDS[:4], METHODS, POLICIES):
        yield "rastrigin", 20, index, seed, method, policy, STEP, 1e-6
    for n, index, seed, method, policy in product(SIZES, (10, 11), FRESH, METHODS,
                                                ("axes", "hessian", "known")):
        yield "rastrigin", n, index, seed, method, policy, STEP, 0


def measure(worker, case, q, ms=0):
    task, n, index, seed, method, policy, step, sigma = case
    interval = {"periodic": 200, "refresh100": 100}.get(policy, 0)
    mode = "hessian" if interval else policy
    args = [worker, task, str(n), str(seed), method, mode, str(step), str(sigma),
            str(interval), str(ms)]
    initial, line = subprocess.check_output(args, input=q, text=True).splitlines()
    fields = line.split()
    calls, probes, fits, hit, axes, eigen, other = map(int, fields[:7])
    best, error, elapsed, score = map(float, fields[7:])
    if not (len(initial.split()) == 100 and 100+axes+eigen+other+probes == calls
            and fits*(2*n*n+1) == probes and 0 <= best <= error < float("inf")
            and 0 <= hit <= calls and bool(hit) == (best <= 1e-6)
            and (sigma or best == error)
            and (0 < elapsed <= ms/1000 if ms else calls == 100000)):
        raise ValueError((case, line))
    if not ms and mode in ("auto", "hessian"):
        if not (fits >= 1 and 1/n-1e-10 <= score <= 1+1e-10):
            raise ValueError((case, line))
    return dict(task=task, n=n, rotation=index, seed=seed, method=method, policy=policy,
                step=step, sigma=sigma, initial=hashlib.sha256(initial.encode()).hexdigest(),
                calls=calls, probes=probes, fits=fits, first=hit, axes=axes, eigen=eigen,
                other=other, best=best, error=error, seconds=elapsed,
                alignment=score if score >= 0 else "")


def timed(worker, matrices):
    for method in METHODS:
        measure(worker, ("rastrigin", 20, 1, 185399, method, "auto", STEP, 0),
                matrices[20, 1], 150)
    pairs = list(product(TASKS, (1, 2), SEEDS[:2], METHODS))
    rng = random.Random(647)
    for rep in range(3):
        rng.shuffle(pairs)
        for task, index, seed, method in pairs:
            order = list(POLICIES)
            rng.shuffle(order)
            for position, policy in enumerate(order):
                case = task, 20, index, seed, method, policy, STEP, 0
                yield dict(measure(worker, case, matrices[20, index], 150),
                           repeat=rep, position=position)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("worker", type=Path)
    parser.add_argument("out", type=Path)
    parser.add_argument("--jobs", type=int, default=1)
    parser.add_argument("--matrices", type=Path)
    parser.add_argument("--cpu", type=int, help="pin the timing series on Linux")
    args = parser.parse_args()
    args.out.mkdir(parents=True)
    matrices = {(20, i): load_matrix(REF, 20, i) for i in range(4)}
    if args.cpu is not None:
        original = os.sched_getaffinity(0)
        os.sched_setaffinity(0, {args.cpu})
    try:
        times = list(timed(args.worker, matrices))
    finally:
        if args.cpu is not None:
            os.sched_setaffinity(0, original)
    save(args.out / "timing.csv", times)
    print(len(times), "timings", flush=True)
    for n, index in product(SIZES, (10, 11)):
        q = matrices[n, index] = load_matrix(args.matrices, n, index)
        (args.out / f"q{n}-{index}.txt").write_bytes(q.encode())
    with (RECOVERY / "runs.csv").open() as stream:
        controls = {(r["task"], int(r["rotation"]), int(r["seed"]), r["method"], r["frame"]):
                    (r["initial"], float(r["error"]), int(r["strict"]))
                    for r in csv.DictReader(stream)
                    if r["n"] == "20" and int(r["rotation"]) < 4 and int(r["seed"]) in SEEDS[:4]
                    and r["frame"] in ("axes", "eigen", "hessian")}

    def one(case):
        return measure(args.worker, case, matrices[case[1], case[2]])

    starts, rows = {}, []
    cases = list(dict.fromkeys(design()))
    with ThreadPoolExecutor(max_workers=args.jobs) as pool:
        for r in pool.map(one, cases):
            key = r["task"], r["rotation"], r["seed"], r["method"], r["policy"]
            if r["step"] == STEP and not r["sigma"] and key in controls:
                if controls.pop(key) != (r["initial"], r["error"], r["first"]):
                    raise ValueError(f"Failed 6.4.6 replay: {key}")
            rows.append(r)
            if len(rows) % 250 == 0:
                print(len(rows), flush=True)
    if controls:
        raise ValueError("Incomplete controls")
    for r in rows + times:
        key = r["task"], r["n"], r["seed"]
        if starts.setdefault(key, r["initial"]) != r["initial"]:
            raise ValueError(key)
    save(args.out / "runs.csv", rows)
    print(len(rows), "fixed trials")


if __name__ == "__main__":
    main()
