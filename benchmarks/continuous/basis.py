"""Compare crossover frames and partial restarts at a fixed DE budget."""
import argparse
from concurrent.futures import ThreadPoolExecutor
import csv
import hashlib
from itertools import product
from pathlib import Path
import subprocess

from rotation import METHODS, SEEDS, SIZES, load_matrix
from study import ROOT, save

REF = ROOT / "docs/benchmark/0.1853/de-rotation"
NEW = range(185500, 185508)
FACTORS = list(product(("axes", "eigen", "switch"), ("none", "box", "local")))
TASKS = ("rastrigin", "rosenbrock", "ellipsoid")


def cases():
    for task in TASKS:
        blocks = [(range(4), SEEDS)]
        if task == "rastrigin":
            blocks.append((range(4, 7), NEW))
        for indices, seeds in blocks:
            for n, index, seed, method in product(SIZES, indices, seeds, METHODS):
                for frame, restart in FACTORS:
                    yield task, n, index, seed, method, frame, restart
                if task == "rastrigin" and index:
                    yield task, n, index, seed, method, "known", "none"


def measure(worker, case, q):
    task, n, index, seed, method, frame, restart = case
    command = [worker, task, str(n), str(seed), method, frame, restart]
    initial, result = subprocess.check_output(command, input=q, text=True).splitlines()
    calls, error, *counts = result.split()
    loose, medium, strict, resets, projected, repairs = map(int, counts)
    trials = 99900 - 50*resets
    if not (int(calls) == 100000 and len(initial.split()) == 100 and
            0 <= resets <= 19 and (restart != "none" or resets == 0) and
            0 <= projected <= trials and 0 <= float(error) < float("inf") and
            (projected == 0 if frame == "axes" else
             0 < projected < trials if frame == "switch" else projected == trials)):
        raise ValueError((case, result))
    for hit, target in zip((loose, medium, strict), (1e-2, 1e-4, 1e-6)):
        if not 0 <= hit <= 100000 or bool(hit) != (float(error) <= target):
            raise ValueError((case, result))
    return dict(task=task, n=n, rotation=index, seed=seed, method=method,
                frame=frame, restart=restart, initial=hashlib.sha256(initial.encode()).hexdigest(),
                error=float(error), loose=loose, medium=medium, strict=strict,
                resets=resets, projected=projected, repairs=repairs)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("worker", type=Path)
    parser.add_argument("out", type=Path)
    parser.add_argument("--jobs", type=int, default=1)
    parser.add_argument("--matrices", type=Path, help="reuse checksummed validation rotations")
    args = parser.parse_args()
    args.out.mkdir(parents=True)
    matrices = {}
    for n, i in product(SIZES, range(7)):
        q = load_matrix(REF, n, i) if i < 4 else load_matrix(args.matrices, n, i)
        matrices[n, i] = q
        if i >= 4:
            (args.out / f"q{n}-{i}.txt").write_bytes(q.encode())
    with (REF / "timing.csv").open() as stream:
        controls = {(r["task"], int(r["n"]), int(r["rotation"]), int(r["seed"]), r["method"]):
                    (r["initial"], float(r["100k_error"]), int(r["100k_hit"]))
                    for r in csv.DictReader(stream) if r["repeat"] == "0" and r["task"] in TASKS}
    starts, rows = {}, {}
    def one(case):
        return measure(args.worker, case, matrices[case[1], case[2]])

    with ThreadPoolExecutor(max_workers=args.jobs) as pool:
        for case, r in zip(cases(), pool.map(one, cases())):
            task, n, index, seed, method, frame, restart = case
            if starts.setdefault((task, n, seed), r["initial"]) != r["initial"]:
                raise ValueError(f"Unpaired initialization: {case}")
            if index < 4 and (frame, restart) == ("axes", "none"):
                if controls.pop(case[:5]) != (r["initial"], r["error"], r["strict"]):
                    raise ValueError(f"Failed 6.4.4 replay: {case}")
            if restart != "none" and not r["resets"]:
                baseline = rows[(*case[:-1], "none")]
                if any(r[k] != baseline[k] for k in ("error", "strict", "projected", "repairs")):
                    raise ValueError(f"Changed inactive restart: {case}")
            rows[case] = r
            if len(rows) % 500 == 0:
                print(len(rows), flush=True)
    if controls:
        raise ValueError("Missing controls")
    save(args.out / "runs.csv", list(rows.values()))
    print(len(rows), "trials complete")


if __name__ == "__main__":
    main()
