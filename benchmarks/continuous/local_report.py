"""Audit local blocks and compare marginal outcomes against the frozen Research runs."""
import argparse
from collections import defaultdict
import csv
import gzip
import hashlib
import io
import json
import math
from pathlib import Path
from statistics import median
import sys
import tarfile
import tempfile

from local_series import BASE, BLOCK, BUDGET, LOCAL, ROOT, SEEDS, SIZES, TASKS, cases, sha

sys.path.insert(0, str(ROOT/"benchmarks"))
from compact import HITS, TASKS as SPEC, require, validate
from multi.collect import table
from portability import TOLERANCE, evaluate
from report import TARGETS, success
from series import name, trial

METHODS = ("ga", "de", "pso", *LOCAL, "simplex_single", "hill_single")


def replay(worker, row, key):
    task, n, seed = key
    case = task, n, row["method"], seed
    with tempfile.TemporaryDirectory() as temp:
        folder = Path(temp)/name(case)
        require(trial(worker, case, BUDGET, folder).returncode == 0, case)
        with (folder/"runs.csv").open(newline="") as stream:
            actual, = csv.DictReader(stream)
        with (folder/"trace.csv").open(newline="") as stream:
            initial, = (r["population_sha256"] for r in csv.DictReader(stream)
                        if r["event"] == "initial")
        require(initial == row["initial"], case)
        for field in ("configuration", "calls", "status", "error", *HITS):
            require(actual[field] == row[field], (case, field, actual[field], row[field]))


def controls(worker):
    with tarfile.open(BASE) as archive:
        meta = json.load(archive.extractfile("input/manifest.json"))
        data = list(csv.DictReader(io.TextIOWrapper(archive.extractfile("input/runs.csv"))))
    validate(meta, data)
    require(meta["plan"]["profile"] == "research", "wrong controls")
    rows, pools = [], {}
    for r in data:
        if r["task"] not in TASKS:
            continue
        key = r["task"], int(r["instance"]), int(r["seed"])
        require(r["status"] == "budget" and int(r["calls"]) == BUDGET, key)
        require(r["initial"] and pools.setdefault(key, r["initial"]) == r["initial"], key)
        if worker and key[2] == SEEDS.start:
            replay(worker, r, key)
        rows.append(dict(task=key[0], n=key[1], seed=key[2], method=r["method"],
                         calls=BUDGET, status="budget", error=float(r["error"]),
                         **{k: int(r[k] or 0) for k in HITS}))
    return rows, pools


def point(task, n, raw):
    x = list(map(float, raw.split(",")))
    lo, hi = SPEC[task]["bounds"]
    require(len(x) == n and all(lo <= v <= hi for v in x), raw)
    return x


def local(folder, pools, starts, block):
    meta = json.loads((folder/"manifest.json").read_bytes())
    require(meta["schema"] == "gaul-local-v1" and meta["inputs"] == sha(BASE)
            and meta["budget"] == BUDGET and meta["block"] == block
            and meta["seeds"] == [SEEDS.start, SEEDS.stop-1] and meta["threads"] == 1, meta)
    raw = gzip.decompress((folder/"blocks.csv.gz").read_bytes())
    require(hashlib.sha256(raw).hexdigest() == meta["blocks"], "block checksum")
    reader = csv.DictReader(io.StringIO(raw.decode("ascii")))
    for task, n, seed, method in cases():
        hits = dict.fromkeys(HITS, 0)
        best = math.inf
        key = task, n, seed
        for i in range(BUDGET//block):
            row = next(reader, None)
            require(row and (row["task"], int(row["n"]), int(row["seed"])) == key
                    and row["method"] == method and int(row["block"]) == i
                    and row["pool"] == pools[key], (key, method, i))
            require(int(row["calls"]) == block and int(row["skipped"]) >= 0
                    and (method == "simplex" or not int(row["skipped"])), row)
            start = point(task, n, row["start"])
            require(starts.setdefault((key, i), start) == start, "different local starts")
            observed = evaluate(task, point(task, n, row["point"]))
            value = float(row["best"])
            absolute, relative = TOLERANCE[task]
            require(math.isfinite(value) and abs(observed-value) <= absolute+relative*abs(observed),
                    (key, value, observed))
            initial = evaluate(task, start)
            require(value <= initial+absolute+relative*abs(initial), "lost initial value")
            best = min(best, value)
            previous = 0
            for field, target in zip(HITS, TARGETS):
                hit = int(row[field])
                require(0 <= hit <= block and bool(hit) == (abs(value) <= float(target))
                        and (hit or block+1) >= previous, row)
                previous = hit or block+1
                if hit and not hits[field]:
                    hits[field] = i*block+hit
        if block == BUDGET:
            method += "_single"
        yield dict(task=task, n=n, seed=seed, method=method, calls=BUDGET,
                   status="budget", error=abs(best), **hits)
    require(next(reader, None) is None, "extra local rows")


def report(folder, out, worker=None):
    rows, pools = controls(worker)
    starts = {}
    rows.extend(local(folder/"multi", pools, starts, BLOCK))
    rows.extend(local(folder/"single", pools, starts, BUDGET))
    groups = defaultdict(list)
    for row in rows:
        groups[row["task"], row["n"], row["method"]].append(row)
    summary = []
    lines = ["# Standalone search at 100000 calls", "",
             "Strict hits out of 100 at absolute error at most 1e-6. "
             "Local solvers use ten starts or one start per trial. Each trial is one observation.", "",
             "| Task | D | GA | DE | PSO Classic | Simplex ×10 | Hill ×10 | Simplex ×1 | Hill ×1 |",
             "| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |"]
    for task in TASKS:
        for n in SIZES:
            counts = []
            for method in METHODS:
                trials = groups.pop((task, n, method))
                require(sorted(t["seed"] for t in trials) == list(SEEDS), "trial coverage")
                errors = sorted(t["error"] for t in trials)
                for target, field in zip(TARGETS, HITS):
                    stats = success(trials, field)
                    summary.append(dict(task=task, n=n, method=method, target=target,
                                        total=len(trials), median_error=median(errors),
                                        error_low95=errors[39], error_high95=errors[60], **stats))
                counts.append(str(stats["hits"]))
            lines.append(f"| {task} | {n} | " + " | ".join(counts) + " |")
    require(not groups, "unexpected trials")
    lines.extend(["", "See summary.csv for marginal Wilson intervals, median error intervals, "
                  "evaluation counts to target and ERT. No paired or timing tests.", ""])
    out.mkdir(parents=True)
    table(out/"summary.csv", summary)
    (out/"report.md").write_bytes("\n".join(lines).encode())
    table(out/"runs.csv", sorted(rows, key=lambda r: (r["task"], r["n"], r["seed"], r["method"])))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path)
    parser.add_argument("out", type=Path)
    parser.add_argument("--check-worker", type=Path,
                        help="also replay 48 population controls using the original toolchain")
    args = parser.parse_args()
    report(args.folder, args.out, args.check_worker)
