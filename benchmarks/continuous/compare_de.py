"""Compare the fixed-budget 6.4 and 6.4.1 pilots with matched initial points."""
import argparse
import csv
from pathlib import Path
import random
from statistics import median

ROOT = Path(__file__).resolve().parents[2]
REFERENCE = ROOT / "docs/benchmark/0.1853/continuous/real-runs.csv"


def read(path):
    trials = {}
    with path.open(newline="") as stream:
        for row in csv.DictReader(stream):
            key = row["task"], int(row["n"]), int(row["seed"]), row["algorithm"]
            if key in trials or not row["initial"]:
                raise ValueError(f"Invalid trial: {key}")
            trials[key] = row
    if len(trials) != 480:
        raise ValueError(f"Incomplete pilot: {path}")
    return trials


def compare(before, after):
    if before.keys() != after.keys():
        raise ValueError("Different trial keys")
    groups = {}
    for key in sorted(before):
        old, new = before[key], after[key]
        if old["initial"] != new["initial"]:
            raise ValueError(f"Initial population changed: {key}")
        if key[-1] != "de":
            if old != new:
                raise ValueError(f"Control changed: {key}")
            continue
        groups.setdefault(key[:2], []).append((old, new))

    rng = random.Random(641853)
    for (task, n), pairs in groups.items():
        delta = [float(b["error"]) - float(a["error"]) for a, b in pairs]
        samples = sorted(median(rng.choices(delta, k=len(delta))) for _ in range(10000))
        yield dict(task=task, n=n, pairs=len(delta),
                   old_median=median(float(a["error"]) for a, b in pairs),
                   new_median=median(float(b["error"]) for a, b in pairs),
                   paired_median=median(delta), low=samples[249], high=samples[9749],
                   gained=sum(bool(b["strict"]) and not a["strict"] for a, b in pairs),
                   lost=sum(bool(a["strict"]) and not b["strict"] for a, b in pairs),
                   retained=sum(bool(a["strict"] and b["strict"]) for a, b in pairs))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("corrected", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--reference", type=Path, default=REFERENCE)
    args = parser.parse_args()
    rows = list(compare(read(args.reference), read(args.corrected)))
    with args.output.open("x", newline="") as f:
        writer = csv.DictWriter(f, fieldnames=rows[0], lineterminator="\n")
        writer.writeheader()
        writer.writerows(rows)


if __name__ == "__main__":
    main()
