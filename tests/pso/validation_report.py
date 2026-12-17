"""Check held-out PSO trials and compare policies within each seed."""
import argparse
from itertools import product
from pathlib import Path
from random import Random
from statistics import median

from compare import TARGET, require, write
from extended import read
from joint import FIELDS, SEEDS as PREVIOUS, run
from joint_report import verify
from switching import run as control
from validation import BLOCK, DIMS, FUNCTIONS, SEEDS, FULL, REVERSED, HILL, SIMPLEX, cases

PAIRS = ((REVERSED, FULL), (REVERSED, SIMPLEX), (FULL, HILL), (SIMPLEX, HILL))


def load(rows, expected):
    require(min(SEEDS) > max(PREVIOUS), "overlapping seeds")
    data, starts = {}, {}
    for r in rows:
        variant = r["budget"], r["method"], r["state"]
        key = int(r["dim"]), r["function"], int(r["seed"]), int(r["block"]), variant
        require(key not in data, "duplicate case")
        require(starts.setdefault(key[:3], r["initial"]) == r["initial"], "unequal start")
        stats = verify(r)
        data[key] = (max(TARGET, stats["error"]), int(r["first_hit"]), stats["error"])
    require(set(data) == set(expected), "coverage")
    return data


def interval(deltas):
    # Resample whole seeds, keeping all six paired functions together.
    rng = Random(1852)
    draws = sorted(sum(rng.choices(deltas, k=len(deltas))) for _ in range(10000))
    return draws[249], draws[9749]


def aggregate(data):
    for d, (a, b) in product(DIMS, PAIRS):
        deltas = [0]*len(SEEDS)
        all_pairs = []
        for f in (*FUNCTIONS, "all"):
            if f == "all":
                pairs = all_pairs
            else:
                pairs = [(data[d, f, s, BLOCK, a], data[d, f, s, BLOCK, b]) for s in SEEDS]
                all_pairs.extend(pairs)
                for i, (x, y) in enumerate(pairs):
                    deltas[i] += bool(x[1]) - bool(y[1])
            winners = [(x[1], y[1]) for x, y in pairs if x[1] and y[1]]
            result = dict(dim=d, function=f, first=a[1], second=b[1], cases=len(pairs),
                          first_hits=sum(bool(x[1]) for x, y in pairs),
                          second_hits=sum(bool(y[1]) for x, y in pairs),
                          first_only=sum(bool(x[1]) and not y[1] for x, y in pairs),
                          second_only=sum(bool(y[1]) and not x[1] for x, y in pairs),
                          capped_wins=sum(x[0] < y[0] for x, y in pairs),
                          capped_losses=sum(x[0] > y[0] for x, y in pairs),
                          both=len(winners), first_earlier=sum(u < v for u, v in winners),
                          second_earlier=sum(v < u for u, v in winners),
                          median_first="", median_second="", delta_low="", delta_high="")
            if f == "all":
                require(sum(deltas) == result["first_hits"]-result["second_hits"], "pairs")
                result["delta_low"], result["delta_high"] = interval(deltas)
            else:
                result["median_first"] = median(x[2] for x, y in pairs)
                result["median_second"] = median(y[2] for x, y in pairs)
            yield result


def smoke(exe):
    sample = [(d, f, s, BLOCK, v) for d, f, s in
              ((20, "rosenbrock", min(SEEDS)), (40, "ellipsoid", max(SEEDS)))
              for v in (FULL, REVERSED, HILL, SIMPLEX)]
    rows = [run(exe, case) for case in sample]
    load(rows, sample)
    for row, case in zip(rows, sample):
        d, f, s, block, variant = case
        if variant in (HILL, SIMPLEX):
            ref = control(exe, (f, d, s, block, variant[1]))[-1]
            require(all(row[k] == ref[k] for k in FIELDS), "switching control")
        else:
            require(row == run(exe, case), "replay")
    require(interval([1, 1]) == (2, 2), "paired interval")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path, nargs="?")
    parser.add_argument("--summary", type=Path)
    parser.add_argument("--smoke")
    args = parser.parse_args()
    if args.smoke:
        smoke(args.smoke)
    elif args.folder:
        results = list(aggregate(load(read(args.folder / "runs.csv.gz"), cases())))
        if args.summary:
            write(args.summary, results)
        else:
            require(read(args.folder / "summary.csv") ==
                    [{k: str(v) for k, v in r.items()} for r in results], "summary")
        print(*results[0])
        for r in results:
            if r["function"] == "all":
                print(*r.values())
    else:
        parser.error("supply a folder or --smoke executable")
