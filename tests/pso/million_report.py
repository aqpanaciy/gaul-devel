"""Verify uninterrupted PSO trajectories and compare larger evaluation budgets."""
import argparse
from itertools import product
from math import dist
from pathlib import Path
from statistics import median

from compare import TARGET, require, write
from extended import read
from joint import run as baseline
from joint_report import verify
from million import BLOCK, BUDGETS, DIMS, FUNCTIONS, SEEDS, VARIANTS, run
from validation import FULL, REVERSED, HILL, SIMPLEX


def key(r):
    return (r["function"], int(r["dim"]), int(r["seed"]),
            (r["budget"], r["method"], r["state"]))


def check(rows, ref):
    require(len(rows) == len(BUDGETS), "missing checkpoint")
    first = rows[0]
    require(all(str(first[k]) == str(v) for k, v in ref.items() if k != "skipped"),
            "200k prefix differs")
    # Stopping inside Simplex can reject pending requests at 200k.
    # An uninterrupted solver must not count these as skipped.
    extra = int(ref["skipped"])-int(first["skipped"])
    if extra:
        # A Simplex callback remains suspended through PSO and any Hill
        # blocks until the next Simplex turn or the end of the run.
        # A single iteration can include D restart evaluations, reflection,
        # contraction and D shrink evaluations. At least one was charged.
        require(first["state"] == "rebase" and ":S:" in first["trace"]
                and 0 < extra <= 2*int(first["dim"])+1, "unexpected skipped requests")
    check_trajectory(rows, ref)
    return bool(extra)


def check_trajectory(rows, ref):
    require(len(rows) == len(BUDGETS), "missing checkpoint")
    cumulative = []
    previous = None
    final_hit = int(rows[-1]["first_hit"])
    for n, r in zip(BUDGETS, rows):
        require(key(r) == key(ref) and int(r["block"]) == BLOCK and
                r["initial"] == ref["initial"], "mismatched setup")
        require(int(r["first_hit"]) == (final_hit if final_hit <= n else 0), "first hit")
        segment = r["trace"].split()
        if previous:
            require(float(previous["error"]) >= float(segment[0].split(":")[4]),
                    "swarm progress across checkpoint")
            for k in ("probes", "skipped", "gains", "repairs", "events", "improved_blocks"):
                require(int(r[k]) >= int(previous[k]), "decreasing " + k)
        cumulative.extend(segment)
        verify(dict(r, trace=" ".join(cumulative)), budget=n)
        previous = r


def load(folder, archive, functions=FUNCTIONS):
    controls = {key(r): r for r in read(archive) if int(r["dim"]) in DIMS}
    data = {}
    pending = 0
    for f in functions:
        for r in read(folder / (f + ".csv.gz")):
            require(r["function"] == f, "function archive")
            data.setdefault(key(r), []).append(r)
    require(set(data) == set(product(functions, DIMS, SEEDS, VARIANTS)), "coverage")
    for case, rows in data.items():
        pending += check(rows, controls[case])
    print(len(data), "prefixes matched,", pending, "with pending Simplex requests")
    return data


def local_minimum(d):
    # Newton iterations on the negative-first-coordinate branch of Rosenbrock.
    # Eliminate the symmetric tridiagonal Hessian without external packages.
    x = [-1.0] + [1.0]*(d-1)
    for _ in range(12):
        gradient = [0.0]*d
        diag = [0.0]*d
        off = []
        for j, (u, v) in enumerate(zip(x, x[1:])):
            gradient[j] += 400*u*(u*u-v) + 2*(u-1)
            gradient[j+1] += 200*(v-u*u)
            diag[j] += 1200*u*u - 400*v + 2
            diag[j+1] += 200
            off.append(-400*u)
        norm = max(map(abs, gradient))
        for j, value in enumerate(off):
            factor = value/diag[j]
            diag[j+1] -= factor*value
            gradient[j+1] -= factor*gradient[j]
        if norm < 1e-10:
            require(min(diag) > 0 and x[0] < 0, "Rosenbrock stationary point")
            return x
        for j in reversed(range(d)):
            if j < d-1:
                gradient[j] -= off[j]*gradient[j+1]
            gradient[j] /= diag[j]
            x[j] -= gradient[j]
    raise ValueError("Newton iteration did not converge")


def soft_share(r):
    # The first half of the rotated axes has weights below 1,000.
    # The sign of the first component disappears on squaring.
    x = list(map(float, r["point"].split()))
    offset = 2*sum(x)/len(x)
    terms = [1e6**(i/(len(x)-1))*(v-offset)**2 for i, v in enumerate(x)]
    return sum(terms[:len(x)//2])/sum(terms) if sum(terms) else 0.0


def aggregate(data, functions=FUNCTIONS):
    minima = {d: local_minimum(d) for d in DIMS}
    for f, d, v in product(functions, DIMS, VARIANTS):
        other = {FULL: REVERSED, REVERSED: FULL, HILL: SIMPLEX, SIMPLEX: HILL}[v]
        matched = {FULL: HILL, REVERSED: SIMPLEX, HILL: FULL, SIMPLEX: REVERSED}[v]
        previous = None
        for i, n in enumerate(BUDGETS):
            rows = [data[f, d, s, v][i] for s in SEEDS]
            errors = [float(r["error"]) for r in rows]
            hits = [int(r["first_hit"]) for r in rows if int(r["first_hit"])]
            result = dict(function=f, dim=d, method=v[1], evaluations=n,
                          hits=len(hits), median_error=median(errors),
                          median_hit=median(hits) if hits else "",
                          mean_probes=sum(int(r["probes"]) for r in rows)/len(rows),
                          new_hits="", improved_misses="", unchanged_misses="",
                          near_target=sum(TARGET < x <= 1e-4 for x in errors),
                          near_local="", median_soft_share="",
                          simplex_blocks=sum(r["trace"].count(":S:") for r in rows),
                          hill_blocks=sum(r["trace"].count(":H:") for r in rows))
            if f == "rosenbrock":
                result["near_local"] = sum(
                    dist(minima[d], map(float, r["point"].split())) <= 0.01 for r in rows)
            if f == "ellipsoid":
                result["median_soft_share"] = round(median(map(soft_share, rows)), 8)
            if previous is not None:
                open_pairs = [(x, y) for x, y in zip(previous, errors) if x > TARGET]
                result.update(new_hits=sum(y <= TARGET for x, y in open_pairs),
                              improved_misses=sum(y < x for x, y in open_pairs),
                              unchanged_misses=sum(y == x for x, y in open_pairs))
            for label, variant in (("order", other), ("policy", matched)):
                pairs = [(max(TARGET, x), max(TARGET, float(data[f, d, s, variant][i]["error"])))
                         for s, x in zip(SEEDS, errors)]
                result[label+"_wins"] = sum(x < y for x, y in pairs)
                result[label+"_losses"] = sum(y < x for x, y in pairs)
                result[label+"_only"] = sum(x == TARGET < y for x, y in pairs)
                result[label+"_missed"] = sum(y == TARGET < x for x, y in pairs)
            yield result
            previous = errors


def smoke(exe):
    for f, d, v in (("rosenbrock", 20, FULL), ("ellipsoid", 40, REVERSED),
                    ("rosenbrock", 20, SIMPLEX), ("ellipsoid", 40, HILL)):
        rows = run(exe, (f, d, 80, v))
        check(rows, baseline(exe, (d, f, 80, BLOCK, v)))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path, nargs="?")
    parser.add_argument("--archive", type=Path, default=Path("docs/pso/validation/runs.csv.gz"))
    parser.add_argument("--summary", type=Path)
    parser.add_argument("--smoke")
    args = parser.parse_args()
    if args.smoke:
        smoke(args.smoke)
    elif args.folder:
        results = list(aggregate(load(args.folder, args.archive)))
        if args.summary:
            write(args.summary, results)
        else:
            require(read(args.folder / "summary.csv") ==
                    [{k: str(v) for k, v in r.items()} for r in results], "summary")
        print("dimension method hits at 200k 500k 1M")
        for d, v in product(DIMS, VARIANTS):
            group = [r for r in results if r["dim"] == d and r["method"] == v[1]]
            print(d, v[1], *(sum(r["hits"] for r in group if r["evaluations"] == n)
                             for n in BUDGETS))
    else:
        parser.error("supply a folder or --smoke executable")
