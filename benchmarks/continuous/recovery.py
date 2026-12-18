"""Estimate hidden DE crossover directions under an inclusive call limit."""
import argparse
from concurrent.futures import ThreadPoolExecutor
import csv
import hashlib
from itertools import product
from pathlib import Path
import subprocess

from basis import METHODS, NEW, REF, ROOT, SEEDS, SIZES, TASKS
from rotation import load_matrix
from study import save

BASIS = ROOT / "docs/benchmark/0.1853/de-basis"
VALIDATE = range(185508, 185516)
FRAMES = ("axes", "eigen", "steps", "directional", "hessian", "multi", "known")


def cases():
    for task in TASKS:
        blocks = [(range(4), SEEDS)]
        if task == "rastrigin":
            blocks.extend([(range(4, 7), NEW), (range(7, 10), VALIDATE)])
        for indices, seeds in blocks:
            for n, index, seed, method, frame in product(SIZES, indices, seeds, METHODS, FRAMES):
                yield task, n, index, seed, method, frame


def measure(worker, case, q):
    task, n, index, seed, method, frame = case
    command = [worker, task, str(n), str(seed), method, frame, "recover"]
    initial, result = subprocess.check_output(command, input=q, text=True).splitlines()
    calls, error, loose, medium, strict, resets, projected, repairs, probes, early, final = result.split()
    expected = dict(directional=n*n+n+1, hessian=2*n*n+1, multi=3*(2*n*n+1)).get(frame, 0)
    if not (int(calls) == 100000 and int(resets) == 0 and int(probes) == expected
            and int(projected) == (0 if frame == "axes" else 99900-expected)
            and 0 <= float(error) < float("inf") and len(initial.split()) == 100):
        raise ValueError((case, result))
    for value in (float(early), float(final)):
        if not 1/n-1e-10 <= value <= 1+1e-10 or (frame == "known" and abs(value-1) > 1e-10):
            raise ValueError((case, value))
    hits = [int(x) for x in (loose, medium, strict)]
    for hit, target in zip(hits, (1e-2, 1e-4, 1e-6)):
        if not 0 <= hit <= 100000 or bool(hit) != (float(error) <= target):
            raise ValueError((case, result))
    return dict(task=task, n=n, rotation=index, seed=seed, method=method, frame=frame,
                initial=hashlib.sha256(initial.encode()).hexdigest(), calls=int(calls),
                probes=int(probes), error=float(error), loose=hits[0], medium=hits[1],
                strict=hits[2], repairs=int(repairs), score101=float(early), score=float(final))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("worker", type=Path)
    parser.add_argument("out", type=Path)
    parser.add_argument("--jobs", type=int, default=1)
    parser.add_argument("--matrices", type=Path)
    args = parser.parse_args()
    args.out.mkdir(parents=True)
    matrices = {}
    for n, i in product(SIZES, range(10)):
        source = REF if i < 4 else BASIS if i < 7 else args.matrices
        q = matrices[n, i] = load_matrix(source, n, i)
        if i >= 7:
            (args.out / f"q{n}-{i}.txt").write_bytes(q.encode())
    with (BASIS / "runs.csv").open() as stream:
        controls = {(r["task"], int(r["n"]), int(r["rotation"]), int(r["seed"]),
                     r["method"], r["frame"]): (r["initial"], float(r["error"]), int(r["strict"]))
                    for r in csv.DictReader(stream)
                    if r["restart"] == "none" and r["frame"] in FRAMES}

    def one(case):
        return measure(args.worker, case, matrices[case[1], case[2]])

    starts, rows = {}, []
    with ThreadPoolExecutor(max_workers=args.jobs) as pool:
        for case, r in zip(cases(), pool.map(one, cases())):
            task, n, index, seed, method, frame = case
            if starts.setdefault((task, n, seed), r["initial"]) != r["initial"]:
                raise ValueError(f"Unpaired initialization: {case}")
            if case in controls and controls.pop(case) != (r["initial"], r["error"], r["strict"]):
                raise ValueError(f"Failed 6.4.5 replay: {case}")
            rows.append(r)
            if len(rows) % 500 == 0:
                print(len(rows), flush=True)
    if controls:
        raise ValueError("Missing controls")
    save(args.out / "runs.csv", rows)
    print(len(rows), "trials complete")


if __name__ == "__main__":
    main()
