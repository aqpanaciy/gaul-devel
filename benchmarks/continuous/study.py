"""Run paired fixed-budget real trials. Wall time is outside this comparison."""
import argparse
from concurrent.futures import ThreadPoolExecutor
import csv
import hashlib
import itertools
import json
from pathlib import Path
import statistics
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[2]
ALGORITHMS = ("ga", "de", "pso")


def measure(args, case, *, parameters=None):
    task, n, seed, algorithm = case
    out = args.out / f"{task}-{n}-{seed}-{algorithm}"
    flags = []
    if parameters is not None:
        weight, cr = parameters
        out = out.with_name(f"{out.name}-{weight}-{cr}")
        flags = ["--de-f", str(weight), "--de-cr", str(cr)]
    subprocess.run([sys.executable, "-B", str(ROOT / "benchmarks/run.py"),
                    "--worker", str(args.worker), "--task", task, "--algorithm", algorithm,
                    "--dimension", str(n), "--budget", "100000", "--seed", str(seed),
                    "--out", str(out), *flags], check=True)
    for line in (out / "SHA256SUMS").read_text().splitlines():
        expected, file = line.split("  ")
        if hashlib.sha256((out / file).read_bytes()).hexdigest() != expected:
            raise ValueError(f"Corrupt trial: {out}")
    if parameters is not None:
        config = json.loads((out / "manifest.json").read_bytes())["configuration"]
        if (config["weight"], config["crossover_probability"]) != parameters:
            raise ValueError(f"Incorrect DE parameters: {out}")
    with (out / "runs.csv").open() as f:
        run, = csv.DictReader(f)
    if run["status"] != "budget" or int(run["calls"]) != 100000:
        raise ValueError(f"Incomplete trial: {out}")
    with (out / "trace.csv").open() as f:
        initial = next(row["population_sha256"] for row in csv.DictReader(f)
                       if row["event"] == "initial")
    return dict(task=task, n=n, seed=seed, algorithm=algorithm, initial=initial,
                error=float(run["error"]), loose=run["hit_1e_2"], medium=run["hit_1e_4"],
                strict=run["hit_1e_6"], repairs=run["repairs"])


def save(path, rows):
    with path.open("x", newline="") as f:
        writer = csv.DictWriter(f, fieldnames=rows[0], lineterminator="\n")
        writer.writeheader()
        writer.writerows(rows)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("worker", type=Path)
    parser.add_argument("out", type=Path)
    parser.add_argument("--jobs", type=int, default=1)
    args = parser.parse_args()
    matrix = json.loads((ROOT / "docs/benchmark/0.1853/matrix.json").read_bytes())
    seeds = matrix["profiles"]["regression"]["seeds"]
    instances = [(k, n) for k, v in matrix["tasks"].items() if v["group"] == "real"
                 for n in v["sizes"]]
    cases = [(task, n, seed, alg) for (task, n), seed, alg in
             itertools.product(instances, seeds, ALGORITHMS)]
    args.out.mkdir(parents=True)
    with ThreadPoolExecutor(max_workers=args.jobs) as pool:
        rows = list(pool.map(lambda case: measure(args, case), cases))
    summary = []
    for task, n in instances:
        group = [r for r in rows if (r["task"], r["n"]) == (task, n)]
        for seed in seeds:
            hashes = {r["initial"] for r in group if r["seed"] == seed}
            if len(hashes) != 1 or not all(hashes):
                raise ValueError(f"Unpaired initialization: {task} {n} {seed}")
        for alg in ALGORITHMS:
            samples = [r for r in group if r["algorithm"] == alg]
            summary.append(dict(task=task, n=n, algorithm=alg, trials=len(samples),
                                median_error=statistics.median(r["error"] for r in samples),
                                **{k: sum(bool(r[k]) for r in samples)
                                   for k in ("loose", "medium", "strict")}))
    save(args.out / "real-runs.csv", rows)
    save(args.out / "real-summary.csv", summary)


if __name__ == "__main__":
    main()
