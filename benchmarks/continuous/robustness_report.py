"""Regenerate fixed-call and fixed-time robustness tables."""
import argparse
from collections import defaultdict
import csv
import hashlib
from itertools import product
from pathlib import Path
from statistics import median

from robustness import METHODS, POLICIES, SEEDS, STEP, TASKS, design
from study import save


def read(path):
    rows = {}
    with path.open() as stream:
        for r in csv.DictReader(stream):
            for name in ("n", "rotation", "seed", "calls", "fits", "probes", "first",
                         "axes", "eigen", "other"):
                r[name] = int(r[name])
            for name in ("step", "sigma", "error", "best", "seconds"):
                r[name] = float(r[name])
            key = tuple(r[k] for k in ("task", "n", "rotation", "seed", "method",
                                        "policy", "step", "sigma"))
            if "repeat" in r:
                key += (int(r["repeat"]),)
            if key in rows or r["calls"] != 100+r["probes"]+r["axes"]+r["eigen"]+r["other"]:
                raise ValueError(key)
            rows[key] = r
    return rows


def table(rows):
    groups = defaultdict(list)
    for k, r in rows.items():
        task, n, index, seed, method, policy, step, sigma = k[:8]
        block = "scale" if index >= 10 else "rotated" if index else "identity"
        groups[block, task, n, method, policy, step, sigma].append(r)
    for key, group in groups.items():
        block, task, n, method, policy, step, sigma = key
        scores = [float(r["alignment"]) for r in group if r["alignment"] != ""]
        proposals = sum(r["calls"]-r["probes"]-100 for r in group)
        yield dict(block=block, task=task, n=n, method=method, policy=policy,
                   step=step, sigma=sigma, trials=len(group),
                   hits=sum(r["error"] <= 1e-6 for r in group),
                   visited=sum(r["best"] <= 1e-6 for r in group),
                   mixed=sum(r.get("mixed", 0) for r in group),
                   median_error=median(r["error"] for r in group),
                   median_best=median(r["best"] for r in group),
                   median_calls=median(r["calls"] for r in group),
                   median_probes=median(r["probes"] for r in group),
                   median_score=median(scores) if scores else "",
                   **{name+"_fraction": sum(r[name] for r in group)/proposals
                      if proposals else "" for name in ("axes", "eigen", "other")})


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("raw", type=Path)
    parser.add_argument("out", type=Path)
    args = parser.parse_args()
    fixed = read(args.raw / "runs.csv")
    timed = read(args.raw / "timing.csv")
    expected = set(product(TASKS, (20,), (1, 2), SEEDS[:2], METHODS, POLICIES,
                           (STEP,), (0,), range(3)))
    if set(fixed) != set(design()) or set(timed) != expected:
        raise ValueError("Unexpected trial matrix")
    reduced = {}
    for key in timed:
        k = key[:-1]
        if k in reduced:
            continue
        repeats = [timed[(*k, rep)] for rep in range(3)]
        if any(r["initial"] != fixed[k]["initial"] or not 0 < r["seconds"] <= .15
               for r in repeats):
            raise ValueError(k)
        # With a deterministic trajectory the middle call count also
        # gives the median error and keeps all counters consistent.
        row = sorted(repeats, key=lambda r: r["calls"])[1]
        row["mixed"] = int(0 < sum(r["error"] <= 1e-6 for r in repeats) < 3)
        reduced[k] = row
    args.out.mkdir(parents=True, exist_ok=True)
    save(args.out / "cells.csv", list(table(fixed)))
    save(args.out / "deadlines.csv", list(table(reduced)))
    files = [args.raw / "runs.csv", args.raw / "timing.csv", *sorted(args.raw.glob("q*.txt")),
             args.out / "cells.csv", args.out / "deadlines.csv"]
    with (args.out / "SHA256SUMS").open("x", newline="") as stream:
        for path in files:
            print(hashlib.sha256(path.read_bytes()).hexdigest(), path.name, sep="  ", file=stream)


if __name__ == "__main__":
    main()
