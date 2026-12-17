"""Audit paired evaluation and wall-time budgets on rotated ellipsoids."""
import argparse
from itertools import combinations, product
from math import isclose, isfinite
from pathlib import Path
from statistics import median

from compare import require, TARGET, write
from extended import read
from race import DIMS, ROTATIONS, SEEDS, METHODS, REPEATS, MARKS, rotation, run, schedule


def unpack(d, values):
    a = list(map(float, values.split()))
    require(len(a) == d*d, "rotation size")
    matrix = [a[j:j+d] for j in range(0, d*d, d)]
    for i, row in enumerate(matrix):
        for j, other in enumerate(matrix):
            dot = sum(x*y for x, y in zip(row, other))
            require(abs(dot-int(i == j)) < 1e-12, "non-orthogonal matrix")
    return matrix


def check(matrix, method, rows):
    d = len(matrix)

    def rotated(x):
        y = [sum(a*b for a, b in zip(row, x)) for row in matrix]
        return sum(1e6**(i/(d-1))*v*v for i, v in enumerate(y))

    check_marks(d, method, rows, rotated, MARKS)


def check_marks(d, method, rows, objective, marks, *, abs_tol=1e-14):
    require(len(rows) == len(marks), "incomplete run")
    first = rows[0]
    hit, when = int(first["hit"]), float(first["hit_time"])
    hill, simplex = int(first["hill"]), int(first["simplex"])
    require(hit >= 0 and isfinite(when) and when >= 0 and bool(hit) == bool(when), "hit")
    require(hill >= 0 and simplex >= 0, "negative counts")
    if hit:
        require(hill+simplex <= hit-20, "local calls")
        if method == "hill":
            require(hill == hit-20, "standalone budget")
    if method != "hybrid":
        require(not simplex, "unexpected Simplex calls")
    if method == "cma":
        require(not hill, "unexpected Hill calls")
    previous = {}
    seen = {}
    for (unit, limit), r in zip(marks, rows):
        require((r["unit"], int(r["limit"])) == (unit, limit), "budget labels")
        require(all(r[k] == first[k] for k in ("initial", "hit", "hit_time", "hill", "simplex")),
                "inconsistent run")
        n, t, error = int(r["calls"]), float(r["elapsed"]), float(r["error"])
        require(n > 0 and 0 <= t < float("inf") and 0 <= error <= float(r["initial"]),
                "invalid checkpoint")
        if unit == "calls":
            require(n == (min(limit, hit) if hit else limit), "call limit")
            success = 0 < hit <= limit
        else:
            require(t <= limit/1000, "time limit")
            success = 0 < when <= limit/1000
        require(success == (error <= TARGET), "target")
        if success:
            require(n == hit and t == when, "late stop")
        elif hit:
            require(n < hit and t <= when, "future hit")
        if unit in previous:
            pn, pt, pe = previous[unit]
            require(pn <= n and pt <= t and pe >= error, "non-monotone result")
        previous[unit] = n, t, error
        value = (t, error, r["point"])
        require(seen.setdefault(n, value) == value, "different results at equal call counts")
        x = list(map(float, r["point"].split()))
        require(len(x) == d and all(-5 <= v <= 5 for v in x), "bounds")
        score = objective(x)
        require(isclose(error, score, rel_tol=1e-8, abs_tol=abs_tol), "objective")
        require((score <= TARGET) == success, "recomputed target")
    by_count = [seen[n] for n in sorted(seen)]
    require(all(a[0] <= b[0] and a[1] >= b[1] for a, b in zip(by_count, by_count[1:])),
            "incompatible budgets")


def load(folder):
    matrices = {}
    for r in read(folder/"rotations.csv.gz"):
        d, rot = int(r["dim"]), int(r["rotation"])
        require((d, rot) not in matrices, "duplicate rotation")
        matrices[d, rot] = unpack(d, r["matrix"])
    require(set(matrices) == set(product(DIMS, ROTATIONS)), "matrix coverage")
    data = {}
    for r in read(folder/"runs.csv.gz"):
        k = (int(r["rep"]), int(r["dim"]), int(r["rotation"]), int(r["seed"]), r["method"])
        data.setdefault(k, []).append(r)
    require(list(data) == list(schedule()), "missing or reordered run")
    starts, reference = {}, {}
    for (_, d, rot, seed, method), rows in data.items():
        check(matrices[d, rot], method, rows)
        require(starts.setdefault((d, rot, seed), rows[0]["initial"]) == rows[0]["initial"],
                "different initial swarm")
        counts = [(r["calls"], r["error"], r["point"]) for r in rows if r["unit"] == "calls"]
        k = d, rot, seed, method
        require(reference.setdefault(k, counts) == counts, "evaluation replay")
    return data


def aggregate(data):
    for d, m in product(DIMS, METHODS):
        cases = [[data[rep, d, rot, seed, m] for rep in REPEATS]
                 for rot, seed in product(ROTATIONS, SEEDS)]
        for i, (unit, limit) in enumerate(MARKS):
            scores = [median(float(rows[i]["error"]) for rows in runs) for runs in cases]
            counts = [median(int(rows[i]["calls"]) for rows in runs) for runs in cases]
            times = [median(float(rows[i]["elapsed"]) for rows in runs) for runs in cases]
            success = [j for j, score in enumerate(scores) if score <= TARGET]
            yield dict(dim=d, method=m, unit=unit, limit=limit,
                       hits=len(success), median_error=median(scores),
                       median_calls=median(counts),
                       median_hit_calls=median(counts[j] for j in success) if success else "",
                       median_hit_ms=round(1000*median(times[j] for j in success), 4) if success else "",
                       raw_hits=sum(float(rows[i]["error"]) <= TARGET for runs in cases for rows in runs))


def paired(data):
    # Compare first hits within the common 500k cap. Each seed/rotation
    # pair contributes once, regardless of the number of timing repeats.
    for d in DIMS:
        for a, b in combinations(METHODS, 2):
            shared = []
            for rot, seed in product(ROTATIONS, SEEDS):
                pair = []
                for method in (a, b):
                    rows = [data[rep, d, rot, seed, method][3] for rep in REPEATS]
                    if float(rows[0]["error"]) <= TARGET:
                        pair.append((int(rows[0]["calls"]), median(float(r["elapsed"]) for r in rows)))
                if len(pair) == 2:
                    shared.append(pair)
            yield dict(dim=d, first=a, second=b, both=len(shared),
                       fewer_first=sum(x[0] < y[0] for x, y in shared),
                       fewer_second=sum(x[0] > y[0] for x, y in shared),
                       faster_first=sum(x[1] < y[1] for x, y in shared),
                       faster_second=sum(x[1] > y[1] for x, y in shared))


def smoke(exe):
    for d in DIMS:
        values = rotation(d, 1700)
        matrix = unpack(d, values)
        starts = set()
        for method in METHODS:
            rows = run(exe, values, d, 136, method)
            check(matrix, method, rows)
            starts.add(rows[0]["initial"])
            require(int(rows[0]["hit"]) > 0, "no hit on smoke case")
        require(len(starts) == 1, "initial pairing")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path, nargs="?")
    parser.add_argument("--summary", type=Path)
    parser.add_argument("--smoke")
    args = parser.parse_args()
    if args.smoke:
        smoke(args.smoke)
    elif args.folder:
        data = load(args.folder)
        results = list(aggregate(data))
        for name, records in (("summary.csv", results), ("pairs.csv", list(paired(data)))):
            if args.summary:
                write(args.summary/name, records)
            else:
                require(read(args.folder/name) ==
                        [{k: str(v) for k, v in r.items()} for r in records], name)
        print("D method hits by calls then time, median calls and ms to hit by 500k")
        for d, m in product(DIMS, METHODS):
            group = [r for r in results if r["dim"] == d and r["method"] == m]
            print(d, m, *(r["hits"] for r in group),
                  group[3]["median_hit_calls"], group[3]["median_hit_ms"])
    else:
        parser.error("supply a folder or --smoke executable")
