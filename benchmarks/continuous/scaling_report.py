"""Reduce the four nested DE checkpoints without counting them as repeats."""
import argparse
from collections import defaultdict
import csv
import hashlib
from pathlib import Path
from statistics import median

from scaling import BUDGETS, cases, save


def summarize(path, followup=False):
    trials, groups = {}, defaultdict(list)
    with path.open() as stream:
        for r in csv.DictReader(stream):
            for name in ("n", "rotation", "seed", "budget", "probes", "population",
                         "proposals", "strict"):
                r[name] = int(r[name])
            for name in ("error", "alignment"):
                r[name] = float(r[name])
            key = tuple(r[k] for k in ("n", "rotation", "seed", "method", "profile", "budget"))
            if key in trials or r["budget"] != r["population"]+r["probes"]+r["proposals"]:
                raise ValueError(key)
            trials[key] = r
            n, index, seed, method, label, budget = key
            groups[n, method, label, budget].append(key)
    expected = {(n, i, seed, method, profile[0], budget)
                for n, i, seed, method, profile in cases(followup) for budget in BUDGETS}
    if set(trials) != expected:
        raise ValueError("Incomplete checkpoint matrix")
    for (n, method, label, budget), keys in groups.items():
        rows = [trials[key] for key in keys]
        control = "central50" if followup else "central100"
        baseline = [trials[(*key[:4], control, budget)] for key in keys]
        if any(a["prefix"] != b["prefix"] for a, b in zip(rows, baseline)):
            raise ValueError("Unpaired initial points")
        cost = [r["strict"] or budget for r in rows]
        reference = [r["strict"] or budget for r in baseline]
        yield dict(n=n, method=method, profile=label, budget=budget, trials=len(rows),
                   hits=sum(bool(r["strict"]) for r in rows),
                   median_error=median(r["error"] for r in rows),
                   median_alignment=median(r["alignment"] for r in rows),
                   probes=rows[0]["probes"], probe_fraction=rows[0]["probes"]/budget,
                   mean_capped_calls=sum(cost)/len(cost),
                   wins=sum(a < b for a, b in zip(cost, reference)),
                   losses=sum(a > b for a, b in zip(cost, reference)))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("raw", type=Path)
    parser.add_argument("out", type=Path)
    parser.add_argument("--followup", type=Path, help="directory with follow-up trials, defaults to raw")
    args = parser.parse_args()
    if args.followup is None:
        args.followup = args.raw
    args.out.mkdir(parents=True, exist_ok=True)
    save(args.out / "cells.csv", list(summarize(args.raw / "runs.csv")))
    save(args.out / "followup-cells.csv", list(summarize(args.followup / "followup.csv", True)))
    files = [args.raw / "runs.csv", args.out / "cells.csv",
             args.followup / "followup.csv", args.out / "followup-cells.csv",
             *sorted(args.followup.glob("q*-12.txt"))]
    with (args.out / "SHA256SUMS").open("x", newline="") as stream:
        for path in files:
            print(hashlib.sha256(path.read_bytes()).hexdigest(), path.name, sep="  ", file=stream)


if __name__ == "__main__":
    main()
