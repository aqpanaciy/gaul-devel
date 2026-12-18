"""Run a paired, one-factor Trap-5 pilot using the suite CLI."""
import argparse
import csv
import hashlib
import json
from pathlib import Path
import random
from statistics import median
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[2]
VARIANTS = {"base": [], "cross": ["--crossover", "singlepoints"],
            "mutation": ["--mutation", "multipoint"],
            "elite": ["--survival", "one_parent_survives"]}


def measure(worker, out, n, seed, budget, variant):
    subprocess.run([sys.executable, "-B", str(ROOT / "benchmarks/run.py"),
                    "--worker", str(worker), "--task", "trap5", "--algorithm", "ga",
                    "--dimension", str(n), "--budget", str(budget), "--seed", str(seed),
                    "--out", str(out), *VARIANTS[variant]], check=True)
    for line in (out / "SHA256SUMS").read_text().splitlines():
        expected, file = line.split("  ")
        if hashlib.sha256((out / file).read_bytes()).hexdigest() != expected:
            raise ValueError(f"Corrupt trial: {out}")
    with (out / "runs.csv").open() as f:
        run, = csv.DictReader(f)
    if run["status"] != "budget" or int(run["calls"]) != budget:
        raise ValueError(f"Incomplete trial: {out}")
    with (out / "trace.csv").open() as f:
        trace = list(csv.DictReader(f))
    initial, = [r["population_sha256"] for r in trace if r["event"] == "initial"]
    last = [r for r in trace if r["event"] == "improvement"][-1]
    blocks = [last["genome"][i:i+5].count("1") for i in range(0, n, 5)]
    if sum([4, 3, 2, 1, 0, 5][k] for k in blocks) != n - int(run["error"]):
        raise ValueError(f"Incorrect incumbent: {out}")
    return dict(n=n, seed=seed, variant=variant, initial=initial, error=int(run["error"]),
                last_improvement=int(last["calls"]), zero_blocks=blocks.count(0),
                mixed_blocks=sum(0 < k < 5 for k in blocks),
                first_hit=run["first_hit"], diversity=float(run["diversity"]))


def summarize(rows, n, variant, rng):
    group = [r for r in rows if r["n"] == n and r["variant"] == variant]
    base = {r["seed"]: r for r in rows if r["n"] == n and r["variant"] == "base"}
    if any(not r["initial"] or r["initial"] != base[r["seed"]]["initial"] for r in group):
        raise ValueError("Initial population mismatch")
    delta = [r["error"] - base[r["seed"]]["error"] for r in group]
    samples = sorted(median(rng.choices(delta, k=len(delta))) for _ in range(10000))
    return dict(n=n, variant=variant, trials=len(group), hits=sum(bool(r["first_hit"]) for r in group),
                median_error=median(r["error"] for r in group),
                collapsed_misses=sum(r["diversity"] == 0 and not r["first_hit"] for r in group),
                wins=sum(d < 0 for d in delta), ties=delta.count(0), losses=sum(d > 0 for d in delta),
                paired_median=median(delta), low=samples[249], high=samples[9749])


def save(path, rows):
    with path.open("x", newline="") as f:
        writer = csv.DictWriter(f, fieldnames=rows[0], lineterminator="\n")
        writer.writeheader()
        writer.writerows(rows)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("worker", type=Path)
    parser.add_argument("out", type=Path)
    args = parser.parse_args()
    matrix = json.loads((ROOT / "docs/benchmark/0.1853/matrix.json").read_bytes())
    profile = matrix["profiles"]["regression"]
    sizes = matrix["tasks"]["trap5"]["sizes"]
    args.out.mkdir(parents=True)
    rows = [measure(args.worker, args.out / f"{n}-{seed}-{v}", n, seed, profile["budget"], v)
            for n in sizes for seed in profile["seeds"] for v in VARIANTS]
    rng = random.Random(631853)
    summary = [summarize(rows, n, v, rng) for n in sizes for v in VARIANTS]
    save(args.out / "trap-runs.csv", rows)
    save(args.out / "trap-summary.csv", summary)


if __name__ == "__main__":
    main()
