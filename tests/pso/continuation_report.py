"""Verify short-block Simplex schedules and compare matched PSO outcomes."""
import argparse
from itertools import product
from pathlib import Path
from statistics import median, mean

from allocation import TEST
from boundaries import BUDGETS
from boundary_report import validate
from compare import TARGET, require, write
from continuation import BLOCKS, DIMS, MODES, cases, run
from extended import FUNCTIONS, read
from local_search import FIELDS


def check(rows):
    validate(rows)
    previous = {}
    for r in rows:
        mode = r["mode"]
        n, b, d, probes, starts, overtakes, hit = (int(r[k]) for k in
            ("evaluations", "block", "dim", "probes", "starts", "overtakes", "first_hit"))
        blocks = probes//b
        require(n == 5*probes and probes == blocks*b, "budget")
        require(0 <= overtakes < blocks, "swarm improvements")
        expected = {"fresh": blocks, "resume": 1, "rebase": 1+overtakes}
        require(starts == expected[mode] and starts*(d+1) <= probes, "solver calls")
        require(0 <= int(r["improved_blocks"]) <= blocks, "improved blocks")
        require(int(r["local_hits"]) == int(hit > 0 and (hit-1) % (5*b) >= 4*b),
                "hit phase")
        require(int(r["events"]) == int(r["resets"]) <= (n-probes-20)//2000, "restarts")
        if mode == "resume" and n < BUDGETS[-1]:
            require(not int(r["skipped"]), "interrupted iteration")
        for field in ("starts", "overtakes", "skipped", "improved_blocks", "gains", "events"):
            value = int(r[field])
            require(previous.get(field, 0) <= value, "decreasing " + field)
            previous[field] = value


def load(folder, archive):
    old = {(int(r["dim"]), r["function"], int(r["seed"])): r
           for r in read(archive) if int(r["dim"]) in DIMS and
           r["policy"] == "fixed" and int(r["block"]) == 400}
    data = {}
    for r in read(folder / "runs.csv.gz"):
        key = (int(r["dim"]), r["function"], int(r["seed"]), int(r["block"]),
               r["mode"], int(r["evaluations"]))
        require(key not in data, "duplicate row")
        data[key] = r
    require(len(data) == len(list(cases()))*len(BUDGETS), "coverage")
    for case in cases():
        rows = [data[case + (n,)] for n in BUDGETS]
        check(rows)
        ref = data[case[:3] + (400, "fresh", BUDGETS[-1])]
        require(rows[0]["initial"] == ref["initial"], "unpaired starts")
        if case[3:] == (400, "fresh"):
            prior = old.pop(case[:3])
            require(all(prior[k] == ref[k] for k in FIELDS), "allocation archive")
        if case[4] == "rebase":
            for r in rows:
                if int(r["starts"]) == 1:
                    other = data[case[:4] + ("resume", int(r["evaluations"]))]
                    require(all(r[k] == other[k] for k in FIELDS), "unnecessary rebuild")
    require(not old, "unmatched control")
    return data


def rank(value, pool):
    return 1 + sum(y < value for y in pool) + (pool.count(value)-1)/2


def aggregate(data):
    variants = list(product(BLOCKS, MODES))
    for n, d, f, (b, mode) in product(BUDGETS, DIMS, FUNCTIONS, variants):
        rows = [data[d, f, s, b, mode, n] for s in TEST]
        values = [float(r["error"]) for r in rows]
        ranks, capped = [], []
        for seed, v in zip(TEST, values):
            pool = [float(data[d, f, seed, length, m, n]["error"]) for length, m in variants]
            ranks.append(rank(v, pool))
            capped.append(rank(max(v, TARGET), [max(y, TARGET) for y in pool]))
        result = dict(evaluations=n, dim=d, function=f, block=b, mode=mode,
                      hits=sum(x <= TARGET for x in values), median_error=median(values),
                      mean_rank=mean(ranks), capped_rank=mean(capped),
                      mean_starts=mean(int(r["starts"]) for r in rows),
                      local_hits=sum(int(r["local_hits"]) for r in rows),
                      mean_improved_blocks=mean(int(r["improved_blocks"]) for r in rows))
        for label, length in (("fresh", b), ("control", 400)):
            ref = [float(data[d, f, s, length, "fresh", n]["error"]) for s in TEST]
            result["wins_vs_" + label] = sum(x < y for x, y in zip(values, ref))
            result["losses_vs_" + label] = sum(x > y for x, y in zip(values, ref))
        yield result


def smoke(exe):
    for d, b in ((20, 400), (40, 50)):
        starts = set()
        for mode in MODES:
            case = d, "rosenbrock", 60, b, mode
            rows = run(exe, case)
            check(rows)
            starts.add(rows[0]["initial"])
            require(rows == run(exe, case), "replay")
        require(len(starts) == 1, "initialisation")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path, nargs="?")
    parser.add_argument("--archive", type=Path, default=Path("docs/pso/allocation/holdout.csv.gz"))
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
        print("dim block mode rank capped hits starts wins/losses vs fresh and vs control")
        for d, b, m in product(DIMS, BLOCKS, MODES):
            group = [r for r in results if (r["evaluations"], r["dim"], r["block"], r["mode"])
                     == (BUDGETS[-1], d, b, m)]
            print(d, b, m, round(mean(r["mean_rank"] for r in group), 3),
                  round(mean(r["capped_rank"] for r in group), 3),
                  sum(r["hits"] for r in group), round(mean(r["mean_starts"] for r in group), 2),
                  *(sum(r[k] for r in group) for k in ("wins_vs_fresh", "losses_vs_fresh",
                                                       "wins_vs_control", "losses_vs_control")))
    else:
        parser.error("supply a folder or --smoke executable")
