"""Verify the screen, replay prefixes and report held-out PSO and DE results."""
import argparse
from itertools import product
import math
from pathlib import Path
from statistics import median, mean

from compare import TARGET, require, write
from extended import BASE, FUNCTIONS, GRID, methods, ranks, read, solve

BUDGETS = (1, 5, 20)


def objective(f, x):
    if f == "sphere":
        return sum(a*a for a in x)
    if f == "rosenbrock":
        return sum(100*(b-a*a)**2 + (1-a)**2 for a, b in zip(x, x[1:]))
    if f == "ackley":
        wave = 0.0
        for a in x:
            wave += math.cos(math.tau*a)
        return (-20*math.expm1(-0.2*math.sqrt(sum(a*a for a in x)/len(x)))
                - math.e*math.expm1(wave/len(x)-1))
    if f == "shifted":
        x = [a + (1.25 if i % 2 else -1.25) for i, a in enumerate(x)]
    if f in ("shifted", "ellipsoid"):
        total = 0.0
        for a in x:
            total += a
        x = [a - 2*total/len(x) for a in x]
        x[0] *= -1
    if f == "ellipsoid":
        return sum(1e6**(i/(len(x)-1))*a*a for i, a in enumerate(x))
    return sum(a*a + 10*(1-math.cos(math.tau*a)) for a in x)


def check(row):
    d, count = int(row["dim"]), int(row["evaluations"])
    x = list(map(float, row["point"].split()))
    error, hit = float(row["error"]), int(row["first_hit"])
    require(0 <= hit <= count and (error <= TARGET) == bool(hit), "hit")
    if count:
        require(len(x) == d and all(-5 <= a <= 5 for a in x), "invalid point")
        require(math.isclose(error, objective(row["function"], x), rel_tol=1e-10,
                             abs_tol=1e-14), "wrong error")
    else:
        require(not x and error > 1e300, "missing result")
    if "ms" in row:
        require(0 <= float(row["last_us"]) <= int(row["ms"])*1000 and
                float(row["elapsed_us"]) >= 20000, "deadline")
    else:
        size = GRID[int(row["config"])][0]
        require(count == 20000 and float(row["time_us"]) > 0, "fixed budget")
        prev = math.inf
        for n, field in ((size, "initial"), (2000, "at2000"), (10000, "at10000"),
                         (count, "error")):
            v = float(row[field])
            require(0 <= v <= prev and (v <= TARGET) == (0 < hit <= n), "checkpoint")
            prev = v


def verify_prefix(base, snapshots):
    points = [(n, float(base[k])) for n, k in
              ((GRID[int(base["config"])][0], "initial"), (2000, "at2000"),
               (10000, "at10000"), (20000, "error"))]
    for r in snapshots:
        points.append((int(r["evaluations"]), float(r["error"])))
    hits = {int(r["first_hit"]) for r in [base, *snapshots]} - {0}
    require(len(hits) <= 1, "inconsistent hits")
    hit = next(iter(hits), 0)
    for n, error in points:
        require((error <= TARGET) == (0 < hit <= n), "inconsistent hit prefix")
    prev, best = -1, math.inf
    for n, error in sorted(points):
        require(error <= best and (prev != n or error == best), "inconsistent prefix")
        prev, best = n, error


def key(r):
    return r["function"], int(r["dim"]), int(r["seed"]), r["method"]


def load_series(folder):
    screen = read(folder / "screen.csv.gz")
    table = ranks(screen)
    require(read(folder / "ranks.csv") == [{k: str(v) for k, v in r.items()} for r in table],
            "rank mismatch")
    configs = methods(table)
    starts = {}
    for row in screen:
        check(row)
        k = row["function"], row["seed"], GRID[int(row["config"])][0]
        require(starts.setdefault(k, row["initial"]) == row["initial"], "screen start")
    fixed, timed = {}, {}
    for label, store in (("fixed", fixed), ("timed", timed)):
        for row in read(folder / (label + ".csv.gz")):
            check(row)
            k = key(row)
            require(GRID[int(row["config"])] == configs[k[-1]], "wrong parameters")
            if label == "timed":
                k += int(row["repeat"]), int(row["ms"])
            require(k not in store, "duplicate trial")
            store[k] = row
    keys = set(product(FUNCTIONS, (10, 20), range(30, 60), configs))
    require(set(fixed) == keys and len(timed) == 9*len(keys), "coverage")
    selected = {}
    for k, base in fixed.items():
        family = k[:3] + (configs[k[-1]][0],)
        require(starts.setdefault(family, base["initial"]) == base["initial"], "holdout start")
        selected[k + (0,)] = base
        snapshots = []
        for rep in range(3):
            block = [timed[k + (rep, ms)] for ms in BUDGETS]
            for a, b in zip(block, block[1:]):
                require(int(a["evaluations"]) <= int(b["evaluations"]) and
                        float(a["last_us"]) <= float(b["last_us"]), "decreasing count")
            snapshots.extend(block)
        verify_prefix(base, snapshots)
        for ms in BUDGETS:
            rows = [timed[k + (rep, ms)] for rep in range(3)]
            selected[k + (ms,)] = sorted(rows, key=lambda x: int(x["evaluations"]))[1]
    return selected, timed, configs


def aggregate(records, configs):
    for ms, f, d, m in product((0, *BUDGETS), FUNCTIONS, (10, 20), configs):
        rows = [records[f, d, seed, m, ms] for seed in range(30, 60)]
        ok = [r for r in rows if int(r["evaluations"])]
        errors = [float(r["error"]) for r in ok]
        yield dict(ms=ms, function=f, dim=d, method=m, valid=len(ok),
                   hits=sum(v <= TARGET for v in errors),
                   median_error=median(errors) if errors else "NA",
                   median_evaluations=median(int(r["evaluations"]) for r in rows))


def compare(records, configs, folder):
    table = ranks(read(folder / "screen.csv.gz"))
    for fields in (("size",), ("c1", "c2"), ("cap",)):
        groups = {}
        for r in table:
            groups.setdefault(tuple(r[k] for k in fields), []).append(r["mean_rank"])
        print(fields, {k: round(mean(v), 3) for k, v in groups.items()})
    for ms in (0, *BUDGETS):
        cases = list(product(FUNCTIONS, (10, 20), range(30, 60)))
        for m in configs:
            scores, wins, losses, counts = [], 0, 0, []
            for case in cases:
                errors = {a: float(records[case + (a, ms)]["error"]) for a in configs}
                v = errors[m]
                scores.append(1 + sum(x < v for x in errors.values())
                              + (sum(x == v for x in errors.values()) - 1) / 2)
                wins += errors["selected"] < v
                losses += errors["selected"] > v
                counts.append(int(records[case + (m, ms)]["evaluations"]))
            print(ms, m, "rank", round(mean(scores), 3), "evaluations", median(counts),
                  "selected W/L", wins, losses)


def smoke(exe):
    for i, f in enumerate(FUNCTIONS):
        for m, config in (("pso", GRID[0 if i % 2 else -1]), ("de", BASE), ("best", BASE)):
            args = exe, m, config, f, 10, 30
            base, = solve(*args)
            timed = list(solve(*args, timed=True))
            for row in [base, *timed]:
                check(row)
            verify_prefix(base, timed)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path, nargs="?")
    parser.add_argument("--smoke")
    parser.add_argument("--summary", type=Path)
    args = parser.parse_args()
    if args.smoke:
        smoke(args.smoke)
    elif args.folder:
        selected, timed, configs = load_series(args.folder)
        rows = list(aggregate(selected, configs))
        if args.summary:
            write(args.summary, rows)
        else:
            require(read(args.folder / "summary.csv") ==
                    [{k: str(v) for k, v in r.items()} for r in rows], "summary mismatch")
        print(configs)
        compare(selected, configs, args.folder)
        for ms, m in product((0, *BUDGETS), configs):
            block = [r for r in rows if r["ms"] == ms and r["method"] == m]
            print(ms, m, "hits", sum(r["hits"] for r in block),
                  "valid", sum(r["valid"] for r in block))
    else:
        parser.error("supply a folder or --smoke executable")
