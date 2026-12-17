"""Run, check and summarize paired sequential PSO and GAUL DE trials."""
import argparse
import csv
import math
from pathlib import Path
from statistics import median
import subprocess

METHODS = ("pso", "de")
FIELDS = "initial at2000 at10000 error first_hit evaluations time_us peak_kib point".split()
TARGET = 1e-6


def require(test, message):
    if not test:
        raise ValueError(message)


def validate(row):
    x = list(map(float, row["point"].split()))
    require(len(x) == int(row["dim"]) and all(-5 <= v <= 5 for v in x), "invalid point")
    if row["function"] == "sphere":
        value = sum(v*v for v in x)
    else:
        value = sum(100 * (b-a*a)**2 + (1-a)**2 for a, b in zip(x, x[1:]))
    error = float(row["error"])
    require(math.isclose(error, value, rel_tol=1e-10), "wrong objective")
    require(int(row["evaluations"]) == 20000, "wrong budget")
    hit = int(row["first_hit"])
    require(0 <= hit <= 20000, "wrong hit")
    previous = math.inf
    for limit, field in zip((40, 2000, 10000, 20000), FIELDS[:4]):
        score = float(row[field])
        require(math.isfinite(score) and 0 <= score <= previous, "incumbent lost")
        require((score <= TARGET) == (0 < hit <= limit), "wrong first hit")
        previous = score
    peak = float(row["peak_kib"])
    require(0 < float(row["time_us"]) < math.inf and
            (peak == -1 or 0 < peak < math.inf), "invalid measurements")


def measure(exe, method, function, dim, seed):
    raw = subprocess.check_output([exe, method, function, str(dim), str(seed)],
                                  text=True, timeout=30)
    fields = raw.strip().split(",")
    require(len(fields) == len(FIELDS), "invalid output")
    row = dict(function=function, dim=dim, seed=seed, method=method,
               **dict(zip(FIELDS, fields)))
    validate(row)
    return row


def replay(exe, rows):
    for row in rows:
        args = [row[k] for k in ("method", "function", "dim", "seed")]
        actual = measure(exe, *args)
        for field in FIELDS[:6] + ["point"]:
            require(list(map(float, actual[field].split())) == list(map(float, row[field].split())),
                    f"mismatch in {field} for {args}")


def run(exe, full):
    for function in ("sphere", "rosenbrock"):
        for dim in ((2, 5, 10, 20) if full else (2, 20)):
            for seed in range(30 if full else 1):
                trials = {m: [] for m in METHODS}
                for repeat in range(5 if full else 2):
                    order = METHODS if (seed + repeat) % 2 == 0 else METHODS[::-1]
                    for method in order:
                        trials[method].append(measure(exe, method, function, dim, seed))
                for method, samples in trials.items():
                    first = samples[0].copy()
                    for field in ("time_us", "peak_kib"):
                        first[field] = median(float(r.pop(field)) for r in samples)
                    require(all(r == samples[0] for r in samples), "unstable replay")
                    yield first
                require(trials["de"][0]["initial"] == trials["pso"][0]["initial"],
                        "different starting values")


def write(path, rows):
    with path.open("x", encoding="ascii", newline="") as stream:
        writer = csv.DictWriter(stream, fieldnames=list(rows[0]), lineterminator="\n")
        writer.writeheader()
        writer.writerows(rows)


def summarize(rows):
    groups = {}
    for row in rows:
        validate(row)
        key = row["function"], int(row["dim"]), row["method"]
        group = groups.setdefault(key, {})
        seed = int(row["seed"])
        require(seed not in group, "duplicate seed")
        group[seed] = row
    require(len(groups) == 16, "incomplete matrix")
    for f in ("sphere", "rosenbrock"):
        for d in (2, 5, 10, 20):
            for m in METHODS:
                data = groups[f, d, m]
                require(set(data) == set(range(30)), "missing seed")
                other = groups[f, d, "de" if m == "pso" else "pso"]
                require(all(r["initial"] == other[s]["initial"] for s, r in data.items()),
                        "unpaired starts")
                hits = [int(r["first_hit"]) for r in data.values() if int(r["first_hit"])]
                wins = sum(float(r["error"]) < float(other[s]["error"]) for s, r in data.items())
                med = {k: median(float(r[k]) for r in data.values())
                       for k in ("error", "time_us", "peak_kib")}
                yield dict(function=f, dim=d, method=m, hits=len(hits), runs=len(data),
                           wins=wins, median_first_hit=median(hits) if hits else "NA", **med)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("exe", nargs="?")
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--out", type=Path, help="new directory for the complete series")
    mode.add_argument("--verify", type=Path, help="check saved data and replay if exe is supplied")
    args = parser.parse_args()
    if args.verify:
        with (args.verify / "runs.csv").open(encoding="ascii") as f:
            rows = list(csv.DictReader(f))
            summary = list(summarize(rows))
        with (args.verify / "summary.csv").open(encoding="ascii") as f:
            require(list(csv.DictReader(f)) == [{k: str(v) for k, v in r.items()}
                                               for r in summary], "summary mismatch")
        if args.exe:
            replay(args.exe, rows)
    elif args.exe:
        if args.out:
            args.out.mkdir()
        rows = list(run(args.exe, bool(args.out)))
        if args.out:
            write(args.out / "runs.csv", rows)
            write(args.out / "summary.csv", list(summarize(rows)))
    else:
        parser.error("supply the study executable or --verify")
