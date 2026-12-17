"""Replay budget decisions and compare held-out PSO/Simplex results."""
import argparse
from itertools import product
from math import isclose, log
from pathlib import Path
from statistics import mean, median

from allocation import BLOCKS, DIMS, SCREEN, TEST, cases, rank_table, run, select
from compare import TARGET, require, write
from extended import FUNCTIONS, read
from extended_report import objective
from local_search import FIELDS

TOTAL = 200000


def verify(row):
    d, b, n, probes, hit = (int(row[k]) for k in
                           ("dim", "block", "evaluations", "probes", "first_hit"))
    error, initial = float(row["error"]), float(row["initial"])
    x = [float(v) for v in row["point"].split()]
    require(len(x) == d and all(-5 <= v <= 5 for v in x), "bounds")
    require(0 <= error <= initial and isclose(error, objective(row["function"], x),
            rel_tol=1e-10, abs_tol=1e-14), "score")
    require(n == TOTAL and 0 <= hit <= n and bool(hit) == (error <= TARGET), "budget or hit")
    require(int(row["events"]) == int(row["resets"]) <= (n-probes-20)//2000, "restart")
    require(0 <= int(row["improved_blocks"]) <= int(row["gains"]) <= probes, "gains")
    trace = row["trace"].split()
    if row["policy"] != "feedback":
        cycle = {"ten": 10, "fixed": 5, "half": 2}[row["policy"]]
        require(not trace and probes == (n//cycle if b else 0), "fixed share")
        local_hit = False
        if b and hit:
            start = (hit-1)//(cycle*b)*(cycle*b)
            length = min(cycle*b, n-start)
            local_hit = hit > start + length - length//cycle
    else:
        require(b in BLOCKS and len(trace)*b == probes and trace, "adaptive share")
        expected, calls, improved = 4, 0, 0
        previous = initial
        local_hit = False
        for record in trace:
            blocks, a, mid, end = record.split(":")
            a, mid, end = map(float, (a, mid, end))
            require(int(blocks) == expected and previous == a and a >= mid >= end >= error,
                    "phase sequence")
            calls += expected*b
            require(bool(hit and hit <= calls) == (mid <= TARGET), "swarm phase")
            local_hit |= calls < hit <= calls+b
            calls += b
            require(bool(hit and hit <= calls) == (end <= TARGET), "local phase")
            improved += end < mid
            previous = end
            u, v, w = [log(max(z, 1e-30)) for z in (a, mid, end)]
            gain = (v-w)*expected
            expected = 1 if gain > u-v else 9 if gain < u-v else 4
        require(calls <= n < calls + (expected+1)*b, "tail")
        require(calls < n or previous == error, "last phase")
        require(int(row["improved_blocks"]) == improved, "improved blocks")
    require(int(row["local_hits"]) == int(local_hit), "first hit phase")


def index(rows, chosen=None):
    data, starts = {}, {}
    for r in rows:
        verify(r)
        k = r["function"], int(r["dim"]), int(r["seed"])
        require(starts.setdefault(k, r["initial"]) == r["initial"], "unpaired initialisation")
        key = k + ((int(r["block"]), r["policy"]),)
        require(key not in data, "duplicate")
        data[key] = r
    keys = set(cases(chosen))
    if chosen:
        keys.update(cases(chosen, True))
    require(set(data) == keys, "coverage")
    return data


def replay(screen, archive):
    matched = 0
    for r in read(archive):
        if r["method"] == "simplex" and int(r["seed"]) in SCREEN and int(r["evaluations"]) == TOTAL:
            test = screen[r["function"], int(r["dim"]), int(r["seed"]), (int(r["block"]), "fixed")]
            require(all(test[k] == r[k] for k in FIELDS), "previous Simplex run")
            matched += 1
    require(matched == 240, "archive coverage")


def options(d, chosen):
    return ([(b, "fixed") for b in (*BLOCKS, 0)] +
            [(chosen[d], policy) for policy in ("ten", "half", "feedback")])


def aggregate(data, chosen, ranks):
    for d in DIMS:
        variants = options(d, chosen)
        for f, v in product(FUNCTIONS, variants):
            rows = [data[f, d, seed, v] for seed in TEST]
            errors = [float(r["error"]) for r in rows]
            reference = [float(data[f, d, seed, (chosen[d], "fixed")]["error"]) for seed in TEST]
            scores, fixed_scores = [], []
            for seed, x in zip(TEST, errors):
                pool = [float(data[f, d, seed, alt]["error"]) for alt in variants]
                scores.append(1 + sum(y < x for y in pool) + (pool.count(x)-1)/2)
                if v[1] == "fixed" and v[0]:
                    fixed = pool[:len(BLOCKS)]
                    fixed_scores.append(1 + sum(y < x for y in fixed) + (fixed.count(x)-1)/2)
            yield dict(dim=d, function=f, block=v[0], policy=v[1], chosen=chosen[d],
                       screen_rank=ranks.get((d, v[0]), "") if v[1] == "fixed" else "",
                       fixed_rank=mean(fixed_scores) if fixed_scores else "",
                       hits=sum(x <= TARGET for x in errors), median_error=median(errors),
                       new_hits=sum(x <= TARGET < y for x, y in zip(errors, reference)),
                       missed_hits=sum(y <= TARGET < x for x, y in zip(errors, reference)),
                       mean_rank=mean(scores), mean_probes=mean(int(r["probes"]) for r in rows),
                       wins=sum(x < y for x, y in zip(errors, reference)),
                       losses=sum(x > y for x, y in zip(errors, reference)))


def smoke(exe):
    for d, b in ((5, 400), (40, 20000)):
        starts = set()
        for v in ((0, "fixed"), (b, "fixed"), (b, "feedback")):
            case = "rosenbrock", d, 60, v
            row = run(exe, case)
            verify(row)
            starts.add(row["initial"])
            if v[1] == "feedback":
                require(row == run(exe, case), "replay")
        require(len(starts) == 1, "start")
    for policy in ("ten", "half"):
        verify(run(exe, ("rosenbrock", 10, 79, (8000, policy))))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path, nargs="?")
    parser.add_argument("--archive", type=Path, default=Path("docs/pso/local/runs.csv.gz"))
    parser.add_argument("--summary", type=Path)
    parser.add_argument("--smoke")
    args = parser.parse_args()
    if args.smoke:
        smoke(args.smoke)
    elif args.folder:
        rows = read(args.folder / "screen.csv.gz")
        replay(index(rows), args.archive)
        chosen = select(rows)
        print("Selected", chosen)
        data = index(read(args.folder / "holdout.csv.gz") +
                     read(args.folder / "controls.csv.gz"), chosen)
        results = list(aggregate(data, chosen, rank_table(rows)))
        if args.summary:
            write(args.summary, results)
        else:
            require(read(args.folder / "summary.csv") ==
                    [{k: str(v) for k, v in r.items()} for r in results], "summary")
        print("dim block policy screen_rank hits holdout_rank mean_probes wins losses")
        for d in DIMS:
            for b, policy in options(d, chosen):
                group = [r for r in results if (r["dim"], r["block"], r["policy"]) == (d, b, policy)]
                print(d, b, policy, group[0]["screen_rank"], sum(r["hits"] for r in group),
                      round(mean(r["mean_rank"] for r in group), 3),
                      round(mean(r["mean_probes"] for r in group), 1),
                      sum(r["wins"] for r in group), sum(r["losses"] for r in group))
    else:
        parser.error("supply a folder or --smoke executable")
