"""Regenerate the basis study tables from raw measurements."""
import argparse
from collections import defaultdict
import csv
import hashlib
from pathlib import Path
from statistics import median

from basis import cases
from study import save


def summarize(path):
    trials = {}
    groups = defaultdict(list)
    with path.open() as stream:
        for row in csv.DictReader(stream):
            for name in ("n", "rotation", "seed", "loose", "medium", "strict",
                         "resets", "projected", "repairs"):
                row[name] = int(row[name])
            row["error"] = float(row["error"])
            key = tuple(row[k] for k in ("task", "n", "rotation", "seed", "method",
                                         "frame", "restart"))
            if key in trials:
                raise ValueError(f"Duplicate: {key}")
            trials[key] = row
            task, n, index, seed, method, frame, restart = key
            block = "fresh" if index > 3 else "rotated" if index else "identity"
            groups[block, task, n, method, frame, restart].append(key)
    if set(trials) != set(cases()):
        raise ValueError("Unexpected trial matrix")
    for (block, task, n, method, frame, restart), keys in groups.items():
        rows = [trials[key] for key in keys]
        baseline = [trials[(*key[:5], "axes", "none")] for key in keys]
        same = [trials[(*key[:6], "none")] for key in keys]
        if any(a["initial"] != b["initial"] for a, b in zip(rows, baseline)):
            raise ValueError("Unpaired cases")

        def wins(reference):
            return sum(r["error"] < base["error"] for r, base in zip(rows, reference))

        def losses(reference):
            return sum(r["error"] > base["error"] for r, base in zip(rows, reference))

        yield dict(block=block, task=task, n=n, method=method, frame=frame, restart=restart,
                   trials=len(rows), hits=sum(bool(r["strict"]) for r in rows),
                   median_error=median(r["error"] for r in rows),
                   wins=wins(baseline), losses=losses(baseline),
                   restart_wins=wins(same), restart_losses=losses(same),
                   active=sum(bool(r["resets"]) for r in rows),
                   resets=sum(r["resets"] for r in rows),
                   projected_fraction=sum(r["projected"] for r in rows) /
                                      sum(99900 - 50*r["resets"] for r in rows))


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
