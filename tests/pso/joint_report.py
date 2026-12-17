"""Replay joint PSO schedules, check archived controls and aggregate paired trials."""
import argparse
from itertools import product
from math import isclose, log
from pathlib import Path
from statistics import mean, median

from compare import TARGET, require, write
from extended import read
from extended_report import objective
from joint import BLOCKS, DIMS, SEEDS, FUNCTIONS, FIELDS, FULL, VARIANTS, cases, run
from switching import run as control
from switching_report import rank


def verify(r, *, budget=200000):
    n, b, d, hit, probes = (int(r[k]) for k in
                           ("evaluations", "block", "dim", "first_hit", "probes"))
    last, error = float(r["initial"]), float(r["error"])
    x = list(map(float, r["point"].split()))
    require(len(x) == d and all(-5 <= v <= 5 for v in x), "bounds")
    require(0 <= error <= last and isclose(error, objective(r["function"], x),
            rel_tol=1e-10, abs_tol=1e-14), "score")
    require(n == budget and 0 <= hit <= n and bool(hit) == (error <= TARGET), "budget or hit")
    require(int(r["events"]) == int(r["resets"]) <= (n-probes-20)//2000, "restart")
    policy, first = r["method"].split("-")
    expected = first.upper()
    rewards = {}
    path = ""
    previous_simplex = None
    local_hit = False
    k = 4
    starts = calls = improved = across = 0
    active = resumed = crossed = 0
    for event in r["trace"].split():
        length, solver, count, a, mid, end = event.split(":")
        a, mid, end = map(float, (a, mid, end))
        require(int(length) == k and solver == expected, "allocation or solver")
        require(last == a >= mid >= end >= error, "phase scores")
        calls += k*b
        require((0 < hit <= calls) == (mid <= TARGET), "swarm hit")
        local_hit |= calls < hit <= calls+b
        calls += b
        require((0 < hit <= calls) == (end <= TARGET), "local hit")
        if solver == "S":
            before_hit = not hit or hit > calls-b
            active += before_hit
            if r["state"] == "fresh" or previous_simplex is None or mid < previous_simplex:
                starts += 1
            else:
                resumed += before_hit
                if path.endswith("H"):
                    across += 1
                    crossed += before_hit
            previous_simplex = end
        require(int(count) == starts, "Simplex lifetime")
        improved += end < mid
        last = end
        path += solver
        gain = (mid-end)/mid if mid else 0
        rewards[solver] = (rewards.get(solver, gain)+gain)/2
        expected = "H" if solver == "S" else "S"
        if (policy == "feedback" and len(rewards) == 2 and
                not path.endswith(solver*4) and abs(rewards["S"]-rewards["H"]) > 1e-12):
            expected = max(rewards, key=rewards.get)
        if r["budget"] == "feedback":
            u, v, w = [log(max(z, 1e-30)) for z in (a, mid, end)]
            local = (v-w)*k
            k = 1 if local > u-v else 9 if local < u-v else 4
    require(calls <= n < calls+(k+1)*b and (calls < n or last == error), "tail")
    require(probes == len(path)*b and int(r["local_hits"]) == local_hit, "local budget")
    require(improved == int(r["improved_blocks"]) <= int(r["gains"]) <= probes, "gains")
    return dict(error=error, probes=probes, simplex=path.count("S"), hill=path.count("H"),
                starts=starts, resumes=path.count("S")-starts, across_hill=across,
                simplex_before_hit=active, resumes_before_hit=resumed, across_before_hit=crossed,
                switches=sum(x != y for x, y in zip(path, path[1:])))


def load(folder, archive):
    data, initial, controls = {}, {}, {}
    for r in read(folder / "runs.csv.gz"):
        variant = r["budget"], r["method"], r["state"]
        key = int(r["dim"]), r["function"], int(r["seed"]), int(r["block"]), variant
        require(key not in data, "duplicate")
        require(initial.setdefault(key[:3], r["initial"]) == r["initial"], "unpaired")
        data[key] = verify(r)
        if variant[0] == "fixed" and variant[2] == "fresh":
            controls[key[:4] + (variant[1],)] = r
    require(set(data) == set(cases()), "coverage")
    for r in read(archive):
        key = int(r["dim"]), r["function"], int(r["seed"]), int(r["block"]), r["method"]
        if int(r["evaluations"]) == 200000 and key in controls:
            current = controls.pop(key)
            require(all(current[k] == r[k] for k in FIELDS), "switching control")
    require(not controls, "missing controls")
    return data


def aggregate(data):
    for b, d, f, variant in product(BLOCKS, DIMS, FUNCTIONS, VARIANTS):
        rows = [data[d, f, s, b, variant] for s in SEEDS]
        errors = [r["error"] for r in rows]
        pairs = [(data[d, f, s, b, FULL]["error"], e) for s, e in zip(SEEDS, errors)]
        ranks = [rank(max(e, TARGET), [max(TARGET, data[d, f, s, b, v]["error"])
                                       for v in VARIANTS]) for s, e in zip(SEEDS, errors)]
        yield dict(block=b, dim=d, function=f, budget=variant[0], method=variant[1],
                   state=variant[2], hits=sum(e <= TARGET for e in errors),
                   median_error=median(errors), capped_rank=mean(ranks),
                   full_wins=sum(a < c for a, c in pairs), full_losses=sum(a > c for a, c in pairs),
                   full_new=sum(a <= TARGET < c for a, c in pairs),
                   full_missed=sum(c <= TARGET < a for a, c in pairs),
                   **{k: sum(r[k] for r in rows) for k in rows[0] if k != "error"})


def smoke(exe):
    across = 0
    for b, variant in product(BLOCKS, VARIANTS):
        case = (20, "rosenbrock", 60, b, variant)
        row = run(exe, case)
        stats = verify(row)
        across += stats["across_hill"]
        if variant == FULL:
            require(row == run(exe, case), "replay")
        if variant[0] == "fixed" and variant[2] == "fresh":
            ref = control(exe, ("rosenbrock", 20, 60, b, variant[1]))[-1]
            require(all(row[k] == ref[k] for k in FIELDS), "fixed control")
    # Rosenbrock can improve between every pair of Simplex blocks.
    # Exercise suspended state on plateaus as well.
    for f in ("sphere", "shifted"):
        across += verify(run(exe, (10, f, 60, 400, FULL)))["across_hill"]
    require(across, "no Simplex continuation across Hill")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path, nargs="?")
    parser.add_argument("--archive", type=Path, default=Path("docs/pso/switching/runs.csv.gz"))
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
        print("block budget method state hits rank local% wins losses new missed S H resumes across")
        for b, v in product(BLOCKS, VARIANTS):
            group = [r for r in results if r["block"] == b and
                     (r["budget"], r["method"], r["state"]) == v]
            print(b, *v, sum(r["hits"] for r in group),
                  round(mean(r["capped_rank"] for r in group), 3),
                  round(mean(r["probes"] for r in group)/len(SEEDS)/2000, 2),
                  *(sum(r[k] for r in group) for k in ("full_wins", "full_losses", "full_new",
                    "full_missed", "simplex", "hill", "resumes", "across_hill")))
    else:
        parser.error("supply a folder or --smoke executable")
