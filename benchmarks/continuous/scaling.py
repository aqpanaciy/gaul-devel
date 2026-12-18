"""Compare DE budgets, population sizes and finite-difference costs."""
import argparse
from concurrent.futures import ThreadPoolExecutor
import csv
import hashlib
from itertools import product
import math
from pathlib import Path
import subprocess

from robustness import FRESH, METHODS, ROOT, STEP, load_matrix, save

REF = ROOT / "docs/benchmark/0.1853/de-robustness"
BUDGETS = (100000, 250000, 500000, 1000000)
SIZES = (40, 80, 100)
PROFILES = (("central50", "hessian", STEP, 50),
            ("central100", "hessian", STEP, 100),
            ("central200", "hessian", STEP, 200),
            ("directional", "directional", STEP, 100),
            ("forward", "forward", STEP, 100),
            ("small", "forward", .000005, 100),
            ("known", "known", STEP, 100))


def cases(followup=False):
    if followup:
        profiles = (PROFILES[0], ("directional50", "directional", STEP, 50),
                    ("small50", "forward", .000005, 50))
        return product(SIZES, (12,), range(185519, 185522), METHODS, profiles)
    return product(SIZES, (10, 11), FRESH, METHODS, PROFILES)


def measure(worker, case, q):
    n, index, seed, method, profile = case
    label, stencil, step, count = profile
    args = [worker, "rastrigin", str(n), str(seed), method, stencil, str(step), str(count)]
    initial, *lines = subprocess.check_output(args, text=True, input=q).splitlines()
    points = initial.split()
    if len(points) != count or len(lines) != len(BUDGETS):
        raise ValueError(case)
    start = hashlib.sha256(initial.encode()).hexdigest()
    prefix = hashlib.sha256(" ".join(points[:50]).encode()).hexdigest()
    expected = dict(hessian=2*n*n+1, directional=n*n+n+1,
                    forward=1+2*n+n*(n-1)//2, known=0)[stencil]
    rows = []
    previous, first = math.inf, 0
    for budget, line in zip(BUDGETS, lines):
        fields = line.split()
        calls, probes, proposals, hit = map(int, fields[:4])
        error, score = map(float, fields[4:])
        if not (calls == budget == count+probes+proposals and probes == expected
                and 0 <= error <= previous and math.isfinite(error)
                and 1/n-1e-10 <= score <= 1+1e-10
                and 0 <= hit <= budget and bool(hit) == (error <= 1e-6)
                and (not first or hit == first)):
            raise ValueError((case, line))
        rows.append(dict(n=n, rotation=index, seed=seed, method=method, profile=label,
                         population=count, stencil=stencil, step=step, initial=start,
                         prefix=prefix, budget=budget, probes=probes, proposals=proposals,
                         strict=hit, error=error, alignment=score))
        previous, first = error, hit
    return rows


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("worker", type=Path)
    parser.add_argument("out", type=Path)
    parser.add_argument("--jobs", type=int, default=1)
    parser.add_argument("--followup", action="store_true")
    parser.add_argument("--matrices", type=Path, help="reuse checksummed follow-up rotations")
    args = parser.parse_args()
    args.out.mkdir(parents=True)
    if args.followup:
        matrices = {(n, 12): load_matrix(args.matrices, n, 12) for n in SIZES}
        for (n, index), q in matrices.items():
            (args.out / f"q{n}-{index}.txt").write_bytes(q.encode())
        with ThreadPoolExecutor(max_workers=args.jobs) as pool:
            batches = pool.map(lambda case: measure(args.worker, case, matrices[case[:2]]),
                               cases(True))
            rows = [r for batch in batches for r in batch]
        save(args.out / "followup.csv", rows)
        return
    matrices = {(n, i): load_matrix(REF, n, i) for n, i in product(SIZES, (10, 11))}
    with (REF / "runs.csv").open() as stream:
        controls = {(int(r["n"]), int(r["rotation"]), int(r["seed"]), r["method"], r["policy"]):
                    (r["initial"], float(r["error"]), int(r["first"]))
                    for r in csv.DictReader(stream)
                    if int(r["n"]) in SIZES and r["policy"] in ("known", "hessian")}

    def one(case):
        return measure(args.worker, case, matrices[case[:2]])

    prefixes, starts, rows = {}, {}, []
    with ThreadPoolExecutor(max_workers=args.jobs) as pool:
        for i, batch in enumerate(pool.map(one, cases()), 1):
            r = batch[0]
            key = r["n"], r["seed"]
            if (prefixes.setdefault(key, r["prefix"]) != r["prefix"] or
                    starts.setdefault((*key, r["population"]), r["initial"]) != r["initial"]):
                raise ValueError(f"Unpaired initialization: {key}")
            if r["profile"] in ("central100", "known"):
                case = r["n"], r["rotation"], r["seed"], r["method"], r["stencil"]
                if controls.pop(case) != (r["initial"], r["error"], r["strict"]):
                    raise ValueError(f"Failed 6.4.7 replay: {case}")
            rows.extend(batch)
            if i % 21 == 0:
                print(i, "trajectories", flush=True)
    if controls:
        raise ValueError("Missing controls")
    save(args.out / "runs.csv", rows)


if __name__ == "__main__":
    main()
