"""Summarize recovery by objective, dimension, orientation and DE method."""
import argparse
from collections import defaultdict
import csv
import hashlib
from pathlib import Path
from statistics import median

from recovery import cases
from study import save


def summarize(path):
    trials, groups = {}, defaultdict(list)
    with path.open() as stream:
        for r in csv.DictReader(stream):
            for name in ("n", "rotation", "seed", "calls", "probes", "strict"):
                r[name] = int(r[name])
            for name in ("score", "score101", "error"):
                r[name] = float(r[name])
            key = tuple(r[k] for k in ("task", "n", "rotation", "seed", "method", "frame"))
            if key in trials or r["calls"] != 100000:
                raise ValueError(key)
            trials[key] = r
            task, n, index, seed, method, frame = key
            block = "fresh" if index >= 7 else "rotated" if index else "identity"
            groups[block, task, n, method, frame].append(key)
    if set(trials) != set(cases()):
        raise ValueError("Unexpected trial matrix")
    for (block, task, n, method, frame), keys in groups.items():
        rows = [trials[key] for key in keys]
        baseline = [trials[(*key[:-1], "axes")] for key in keys]
        if any(a["initial"] != b["initial"] for a, b in zip(rows, baseline)):
            raise ValueError("Unpaired cases")
        yield dict(block=block, task=task, n=n, method=method, frame=frame,
                   trials=len(rows), hits=sum(bool(r["strict"]) for r in rows),
                   probes=rows[0]["probes"], cost=sum(r["strict"] or r["calls"] for r in rows),
                   median_error=median(r["error"] for r in rows),
                   median_score101=median(r["score101"] for r in rows),
                   median_score=median(r["score"] for r in rows),
                   wins=sum(r["error"] < base["error"] for r, base in zip(rows, baseline)),
                   losses=sum(r["error"] > base["error"] for r, base in zip(rows, baseline)))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("raw", type=Path)
    parser.add_argument("out", type=Path)
    args = parser.parse_args()
    args.out.mkdir(parents=True, exist_ok=True)
    save(args.out / "cells.csv", list(summarize(args.raw / "runs.csv")))
    files = [args.raw / "runs.csv", *sorted(args.raw.glob("q*.txt")), args.out / "cells.csv"]
    with (args.out / "SHA256SUMS").open("x", newline="") as stream:
        for path in files:
            print(hashlib.sha256(path.read_bytes()).hexdigest(), path.name, sep="  ", file=stream)


if __name__ == "__main__":
    main()
