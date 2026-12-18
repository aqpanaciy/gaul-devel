"""Run paired ZDT pilot trials and retain compact checkpoint and cost records."""
import argparse
from concurrent.futures import ThreadPoolExecutor
import csv
import hashlib
from itertools import product
import json
from pathlib import Path
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from multi.collect import table


def read(path):
    with path.open(newline="", encoding="utf-8") as f:
        return list(csv.DictReader(f))


def trial(item, options=None):
    settings = options or args
    task, seed, budget, mode = item
    out = settings.out / f"{task}-{seed}-{budget}-{mode}"
    cmd = [sys.executable, "-B", str(Path(__file__).resolve().parents[1] / "run.py"),
           "--worker", str(settings.worker), "--seed", str(seed), "--budget", str(budget),
           "--task", task, "--dimension", "30", "--algorithm", "moga",
           "--survival", mode, "--out", str(out)]
    code = subprocess.run(cmd).returncode
    for line in (out / "SHA256SUMS").read_text().splitlines():
        sha, name = line.split("  ")
        if hashlib.sha256((out / name).read_bytes()).hexdigest() != sha:
            raise ValueError(out)
    row, = read(out / "runs.csv")
    if (row["status"], code) not in {("budget", 0), ("resource", 1)}:
        raise ValueError(out)
    trace = read(out / "trace.csv")
    initial, = [r["population_sha256"] for r in trace if r["event"] == "initial"]
    row.update(mode=mode, initial=initial, max_population=max(int(r["size"]) for r in trace),
               max_unique=max(int(r["unique"]) for r in trace))
    metrics = read(out / "summary.csv")
    for m in metrics:
        m.update(mode=mode, budget=budget, **{f"spread_{i}": m.get(f"spread_{i}") for i in range(1, 6)})
    return row, metrics, out


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("worker", type=Path)
    parser.add_argument("out", type=Path)
    parser.add_argument("--jobs", type=int, default=1)
    parser.add_argument("--bounded", action="store_true",
                        help="replay completed controls and compare four capped policies")
    args = parser.parse_args()
    args.out.mkdir(parents=True, exist_ok=False)
    grid = list(product(("zdt1", "zdt2", "zdt3"), range(185200, 185210),
                        (10000, 100000), ("best_set", "pareto_set")))
    if args.bounded:
        grid = [row for row in grid if row[2:] != (100000, "pareto_set")]
        grid.extend(product(("zdt1", "zdt2", "zdt3"), range(185200, 185210),
                            (100000,), ("maximin", "fronts", "nsga2_190", "nsga2")))
    (args.out / "grid.json").write_text(json.dumps(grid), encoding="utf-8")
    initial, prefix = {}, {}
    runs, summaries = [], []
    with ThreadPoolExecutor(args.jobs) as pool:
        for row, metrics, folder in pool.map(trial, grid):
            if args.bounded:
                if row["status"] != "budget" or row["calls"] != row["budget"]:
                    raise ValueError(f"incomplete trial {folder}")
                if row["mode"] != "pareto_set":
                    peak = 200 if row["mode"] == "nsga2" else 290
                    if row["max_population"] != 100 or int(row["peak_size"]) != peak:
                        raise ValueError(f"population bound {folder}")
            seed = row["seed"]
            if initial.setdefault(seed, row["initial"]) != row["initial"]:
                raise ValueError(f"unpaired trial {folder}")
            for m in metrics:
                if int(m["calls"]) <= 10000:
                    key = (row["objective"], seed, row["mode"], m["calls"], m["kind"])
                    values = tuple(m[k] for k in ("hv", "gd", "igd", "unique", "size", "covered"))
                    if prefix.setdefault(key, values) != values:
                        raise ValueError(f"prefix mismatch {folder}")
            runs.append(row)
            summaries.extend(metrics)
    table(args.out / "pilot.csv", runs)
    table(args.out / "checkpoints.csv", summaries)
    manifest = json.loads((folder / "manifest.json").read_bytes())
    for k in ("seed", "seed_sha256", "configuration", "configuration_sha256", "worker", "command"):
        del manifest[k]
    manifest.update(jobs=args.jobs, grid=grid, pilot_sha256=hashlib.sha256(Path(__file__).read_bytes()).hexdigest())
    (args.out / "pilot.json").write_bytes((json.dumps(manifest, indent=2) + "\n").encode())
