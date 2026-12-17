"""Replay solver choices and compare paired PSO runs."""
import argparse
from itertools import product
from pathlib import Path
from statistics import median, mean

from compare import TARGET, require, write
from extended import read
from local_report import check
from switching import BLOCKS, BUDGETS, DIMS, FIELDS, FUNCTIONS, METHODS, SEEDS, cases, run


def replay(rows):
    method = rows[0]["method"]
    check(rows, mixed="-" in method)
    block = int(rows[0]["block"])
    if "-" not in method:
        for r in rows:
            require(not r["trace"], "unexpected trace")
            r["sequence"] = method[0].upper() * (int(r["probes"]) // block)
        return
    policy, first = method.split("-")
    expected = first.upper()
    rewards = {}
    sequence = ""
    last = float(rows[0]["initial"])
    improved = 0
    for r in rows:
        hit = int(r["first_hit"])
        for event in r["trace"].split():
            solver, before, after = event.split(":")
            a, b = float(before), float(after)
            require(solver == expected and 0 <= b <= a <= last, "selection or score")
            last = b
            improved += b < a
            end = (len(sequence)+1)*5*block
            require((a <= TARGET) == (0 < hit <= end-block) and
                    (b <= TARGET) == (0 < hit <= end), "hit phase")
            gain = (a-b)/a if a else 0
            rewards[solver] = (rewards.get(solver, gain)+gain)/2
            sequence += solver
            expected = "H" if solver == "S" else "S"
            if (policy == "feedback" and len(rewards) == 2 and
                    not sequence.endswith(solver*4) and abs(rewards["S"]-rewards["H"]) > 1e-12):
                expected = max(rewards, key=rewards.get)
        require(len(sequence)*block == int(r["probes"]) and last == float(r["error"]),
                "incomplete trace")
        require(improved == int(r["improved_blocks"]), "block improvements")
        r["sequence"] = sequence


def load(folder, archive):
    data = {}
    for r in read(folder / "runs.csv.gz"):
        key = (r["function"], int(r["dim"]), int(r["seed"]), int(r["block"]),
               r["method"], int(r["evaluations"]))
        require(key not in data, "duplicate")
        data[key] = r
    require(len(data) == len(list(cases()))*len(BUDGETS), "coverage")
    for case in cases():
        rows = [data[case + (n,)] for n in BUDGETS]
        replay(rows)
        ref = data[case[:3] + (400, "simplex", BUDGETS[0])]
        require(rows[0]["initial"] == ref["initial"], "unpaired initialisation")
        if case[4].startswith("feedback"):
            for r in rows:
                alt = data[case[:4] + ("alternate-" + case[4][-1], int(r["evaluations"]))]
                if r["sequence"] == alt["sequence"]:
                    require(all(r[k] == alt[k] for k in FIELDS), "identical schedule diverged")
    matched = 0
    for r in read(archive):
        if r["policy"] == "fixed" and int(r["dim"]) in DIMS and int(r["block"]) in BLOCKS:
            row = data[r["function"], int(r["dim"]), int(r["seed"]),
                       int(r["block"]), "simplex", BUDGETS[-1]]
            require(all(row[k] == r[k] for k in FIELDS), "different Simplex control")
            matched += 1
    require(matched == len(data)//(len(METHODS)*len(BUDGETS)), "archive coverage")
    return data


def rank(value, pool):
    return 1 + sum(y < value for y in pool) + (pool.count(value)-1)/2


def aggregate(data):
    for n, b, d, f, method in product(BUDGETS, BLOCKS, DIMS, FUNCTIONS, METHODS):
        rows = [data[f, d, s, b, method, n] for s in SEEDS]
        errors = [float(r["error"]) for r in rows]
        ranks, capped = [], []
        for s, x in zip(SEEDS, errors):
            pool = [float(data[f, d, s, b, m, n]["error"]) for m in METHODS]
            ranks.append(rank(x, pool))
            capped.append(rank(max(x, TARGET), [max(y, TARGET) for y in pool]))
        paths = [r["sequence"] for r in rows]
        # Count choices made while the target was still outstanding,
        # including a local block that first reaches the target.
        open_paths = []
        for path, row in zip(paths, rows):
            hit = int(row["first_hit"])
            count = sum(4*b + i*5*b < hit for i in range(len(path))) if hit else len(path)
            open_paths.append(path[:count])
        result = dict(evaluations=n, block=b, dim=d, function=f, method=method,
                      hits=sum(x <= TARGET for x in errors), median_error=median(errors),
                      mean_rank=mean(ranks), capped_rank=mean(capped),
                      simplex_blocks=sum(p.count("S") for p in paths),
                      hill_blocks=sum(p.count("H") for p in paths),
                      simplex_before_hit=sum(p.count("S") for p in open_paths),
                      hill_before_hit=sum(p.count("H") for p in open_paths),
                      switches=sum(sum(u != v for u, v in zip(p, p[1:])) for p in paths))
        controls = [("simplex", "simplex"), ("hill", "hill")]
        if "-" in method:
            controls.append(("alternate", "alternate-" + method[-1]))
        for label, other in controls:
            ref = [float(data[f, d, s, b, other, n]["error"]) for s in SEEDS]
            result["wins_vs_"+label] = sum(a < c for a, c in zip(errors, ref))
            result["losses_vs_"+label] = sum(a > c for a, c in zip(errors, ref))
            result["new_hits_vs_"+label] = sum(a <= TARGET < c for a, c in zip(errors, ref))
            result["missed_hits_vs_"+label] = sum(c <= TARGET < a for a, c in zip(errors, ref))
        result.setdefault("wins_vs_alternate", "")
        result.setdefault("losses_vs_alternate", "")
        result.setdefault("new_hits_vs_alternate", "")
        result.setdefault("missed_hits_vs_alternate", "")
        yield result


def smoke(exe):
    for m in METHODS[2:]:
        case = ("rosenbrock", 20, 60, 400, m)
        rows = run(exe, case)
        require(rows == run(exe, case), "replay")
        replay(rows)
        if m.startswith("feedback"):
            require("SS" in rows[-1]["sequence"] or "HH" in rows[-1]["sequence"],
                    "no adaptive choices")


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
        print("block method hits_20k hits_100k hits_200k rank_200k simplex hill switches")
        for b, m in product(BLOCKS, METHODS):
            group = [r for r in results if (r["block"], r["method"]) == (b, m)]
            final = [r for r in group if r["evaluations"] == BUDGETS[-1]]
            print(b, m, *(sum(r["hits"] for r in group if r["evaluations"] == n) for n in BUDGETS),
                  round(mean(r["mean_rank"] for r in final), 3),
                  *(sum(r[k] for r in final) for k in ("simplex_blocks", "hill_blocks", "switches")))
    else:
        parser.error("supply a folder or --smoke executable")
