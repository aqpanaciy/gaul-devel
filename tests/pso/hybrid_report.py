"""Verify PSO neighbourhood, restart and coordinate-search experiments."""
import argparse
from itertools import product
from pathlib import Path
from statistics import median

from boundaries import BUDGETS
from boundary_report import validate
from compare import TARGET, require, write
from diversity import FIELDS, run as diversity_run
from extended import FUNCTIONS, read
from hybrid import VARIANTS, cases, finalists, run

BASE = ("global", "collapse", "none")


def check(rows):
    validate(rows)
    previous = gains = 0
    event = None
    for r in rows:
        n, probes, count, when, hit = (int(r[k]) for k in
            ("evaluations", "probes", "events", "first_event", "first_hit"))
        expected = ((n//20 - 1)//5)*20 if r["search"] == "coordinate" else 0
        require(probes == expected and gains <= int(r["gains"]) <= probes//2, "local budget")
        gains = int(r["gains"])
        require(float(r["inertia"]) == 0.7298 and 0 <= float(r["spread"]) <= 0.500001,
                "swarm")
        require(previous <= count <= (n//20 - 1)//100 and count == int(r["resets"]), "resets")
        previous = count
        info = tuple(float(r[k]) for k in ("event_error", "event_spread", "next_spread"))
        if count:
            require(2020 <= when < n and (when-20) % 2000 == 0 and
                    (not hit or hit > when), "restart time")
            require(float(r["error"]) <= info[0] <= float(r["initial"]) and
                    info[0] > TARGET and 0 <= info[1] <= 0.500001 and
                    0 <= info[2] <= 0.500001, "event data")
            if r["trigger"] == "collapse":
                require(info[1] < 0.001, "collapse threshold")
            if event is None:
                event = when, info
            require(event == (when, info), "changed first event")
        else:
            require(not when and not any(info), "unexpected event")


def match(row, old):
    for k in FIELDS:
        require(row[k] == old[k], "different restart control " + k)


def load(folder, archive, pair=None):
    old = {} if pair else {(r["function"], int(r["dim"]), int(r["seed"]), int(r["evaluations"])): r
           for r in read(archive) if r["profile"] == "selected" and
           r["mode"] == "restart" and r["function"] in FUNCTIONS}
    data = {}
    for r in read(folder / ("holdout.csv.gz" if pair else "runs.csv.gz")):
        variant = r["topology"], r["trigger"], r["search"]
        key = r["function"], int(r["dim"]), int(r["seed"]), variant, int(r["evaluations"])
        require(key not in data, "duplicate")
        data[key] = r
    require(len(data) == len(list(cases(pair)))*len(BUDGETS), "coverage")
    for f, d, seed, variant in cases(pair):
        rows = [data[f, d, seed, variant, n] for n in BUDGETS]
        check(rows)
        for n, r in zip(BUDGETS, rows):
            require(r["initial"] == data[f, d, seed, BASE, n]["initial"], "unpaired starts")
            if pair:
                continue
            if variant == BASE:
                match(r, old.pop((f, d, seed, n)))
            top, trigger, search = variant
            ref = data[f, d, seed, (top, "slow", search), n]
            if not int(ref["events"]):
                # Both other criteria imply slow progress at a shared window.
                match(r, ref)
    require(not old, "unmatched archive")
    return data


def aggregate(data):
    for n, f, d, v in product(BUDGETS, FUNCTIONS, (10, 20), VARIANTS):
        top, trigger, search = v
        rows = [data[f, d, s, v, n] for s in range(30, 60)]
        values = [float(r["error"]) for r in rows]
        result = dict(evaluations=n, function=f, dim=d, topology=top, trigger=trigger,
                      search=search, hits=sum(x <= TARGET for x in values),
                      median_error=median(values), flagged=sum(int(r["events"]) > 0 for r in rows),
                      resets=sum(int(r["events"]) for r in rows), probes=int(rows[0]["probes"]),
                      median_gains=median(int(r["gains"]) for r in rows))
        for label, control in (("base", BASE), ("global", ("global", trigger, search)),
                               ("collapse", (top, "collapse", search)),
                               ("plain", (top, trigger, "none"))):
            ref = [float(data[f, d, s, control, n]["error"]) for s in range(30, 60)]
            result["wins_vs_" + label] = sum(a < b for a, b in zip(values, ref))
            result["losses_vs_" + label] = sum(a > b for a, b in zip(values, ref))
        yield result


def holdout(folder, results):
    pair = finalists(results)
    data = load(folder, None, pair)
    print("Holdout", pair, "control hits, challenger hits, challenger wins and losses")
    for n in BUDGETS:
        totals = [0]*4
        for f, d, seed in product(FUNCTIONS, (10, 20), range(10, 30)):
            a, b = [float(data[f, d, seed, v, n]["error"]) for v in pair]
            for i, flag in enumerate((a <= TARGET, b <= TARGET, b < a, b > a)):
                totals[i] += flag
        print(n, *totals)


def smoke(exe):
    control = diversity_run(exe, ("rosenbrock", 10, 30, "selected", "restart"))
    for v in (BASE, ("ring", "flat", "coordinate"), ("grid", "slow", "coordinate")):
        rows = run(exe, ("rosenbrock", 10, 30, v))
        check(rows)
        if v == BASE:
            for a, b in zip(rows, control):
                match(a, b)
        else:
            require(int(rows[-1]["gains"]) > 0, "inactive search")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path, nargs="?")
    parser.add_argument("--archive", type=Path, default=Path("docs/pso/diversity/runs.csv.gz"))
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
                    [{k: str(v) for k, v in row.items()} for row in results], "summary")
            holdout(args.folder, results)
        print("topology trigger search hits_20k hits_100k hits_200k flagged resets wins losses")
        for v in VARIANTS:
            block = [r for r in results if (r["topology"], r["trigger"], r["search"]) == v]
            print(*v, *(sum(r["hits"] for r in block if r["evaluations"] == n) for n in BUDGETS),
                  *(sum(r[k] for r in block if r["evaluations"] == BUDGETS[-1])
                    for k in ("flagged", "resets", "wins_vs_base", "losses_vs_base")))
    else:
        parser.error("supply a folder or --smoke executable")
