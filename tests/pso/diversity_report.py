"""Verify PSO diversity trials and summarise paired interventions."""
import argparse
from itertools import product
from pathlib import Path
from statistics import median

from boundaries import BUDGETS, PROFILES, TASKS
from boundary_report import validate
from compare import TARGET, require, write
from diversity import FIELDS, MODES, cases, run
from extended import FUNCTIONS, read


def check(rows):
    validate(rows)
    events = 0
    first = None
    for r in rows:
        mode = r["mode"]
        size = PROFILES[r["profile"]][0]
        n, hit, count, resets, when = (int(r[k]) for k in
            ("evaluations", "first_hit", "events", "resets", "first_event"))
        inertia = float(r["inertia"])
        require(0 <= float(r["spread"]) <= 0.500001, "spread")
        if mode in ("fixed", "restart"):
            require(inertia == 0.7298, "fixed inertia")
        else:
            require(0.62 <= inertia <= 0.86, "feedback")
        require(events <= count <= (n//size-1)//100, "event count")
        require(resets == (count if mode in ("restart", "both") else 0), "reset count")
        events = count
        info = tuple(float(r[k]) for k in ("event_error", "event_spread", "next_spread"))
        if count:
            require(101*size <= when < n and (when-size) % (100*size) == 0, "window")
            require(not hit or when < hit, "event after hit")
            require(float(r["error"]) <= info[0] <= float(r["initial"]) and
                    info[0] > TARGET and 0 <= info[1] < 0.001 and 0 <= info[2] <= 0.500001,
                    "event data")
            if first is None:
                first = when, info
            require(first == (when, info), "changed first event")
        else:
            require(when == 0 and not any(info), "spurious event")


def paired(a, b):
    require(a["initial"] == b["initial"], "different start")
    for field in ("first_event", "event_error", "event_spread"):
        require(a[field] == b[field], "different trajectory before restart")
    if not int(a["first_event"]):
        require(all(a[k] == b[k] for k in FIELDS), "diverged without restart")


def load(folder, archive):
    old = {(r["function"], int(r["dim"]), int(r["seed"]), r["profile"],
            int(r["evaluations"])): r for r in read(archive) if r["policy"] == "reflect"}
    data = {}
    for r in read(folder / "runs.csv.gz"):
        k = (r["function"], int(r["dim"]), int(r["seed"]), r["profile"],
             r["mode"], int(r["evaluations"]))
        require(k not in data, "duplicate")
        data[k] = r
    require(len(data) == len(list(cases()))*len(BUDGETS), "coverage")
    for f, d, seed, profile, mode in cases():
        key = f, d, seed, profile
        rows = [data[key + (mode, n)] for n in BUDGETS]
        check(rows)
        for n, r in zip(BUDGETS, rows):
            baseline = data[key + ("fixed", n)]
            require(baseline["initial"] == r["initial"], "different initialisation")
            if mode == "fixed":
                ref = old.pop(key + (n,))
                for field in ("initial", "error", "first_hit", "repairs", "point"):
                    require(ref[field] == r[field], "archive mismatch " + field)
            if mode in ("restart", "both"):
                paired(data[key + ("fixed" if mode == "restart" else "adaptive", n)], r)
    require(not old, "unmatched archive")
    return data


def aggregate(data):
    for n, f, d, p, mode in product(BUDGETS, TASKS, (10, 20), PROFILES, MODES):
        rows = [data[f, d, s, p, mode, n] for s in range(30, 60)]
        base = [float(data[f, d, s, p, "fixed", n]["error"]) for s in range(30, 60)]
        values = [float(r["error"]) for r in rows]
        flagged = [r for r in rows if int(r["events"])]
        yield dict(evaluations=n, function=f, dim=d, profile=p, mode=mode,
                   hits=sum(v <= TARGET for v in values), median_error=median(values),
                   wins=sum(a < b for a, b in zip(values, base)),
                   losses=sum(a > b for a, b in zip(values, base)),
                   median_spread=median(float(r["spread"]) for r in rows),
                   flagged=len(flagged), resets=sum(int(r["resets"]) for r in rows),
                   spread_restored=sum(float(r["next_spread"]) >= 0.001 for r in flagged),
                   improved=sum(float(r["error"]) <= 0.99*float(r["event_error"]) for r in flagged),
                   hits_after_event=sum(bool(int(r["first_hit"])) for r in flagged))


def smoke(exe):
    for p in PROFILES:
        group = {m: run(exe, ("rastrigin", 10, 30, p, m)) for m in MODES}
        for rows in group.values():
            check(rows)
        for a, b in (("fixed", "restart"), ("adaptive", "both")):
            for x, y in zip(group[a], group[b]):
                paired(x, y)
        require(int(group["restart"][-1]["resets"]) > 0, "restart not exercised")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path, nargs="?")
    parser.add_argument("--archive", type=Path, default=Path("docs/pso/boundaries/runs.csv.gz"))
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
        fields = ("hits", "wins", "losses", "flagged", "resets", "spread_restored",
                  "improved", "hits_after_event")
        print(*fields)
        for n, p, mode in product(BUDGETS, PROFILES, MODES):
            group = [r for r in results if r["function"] in FUNCTIONS and
                     (r["evaluations"], r["profile"], r["mode"]) == (n, p, mode)]
            print(n, p, mode, *(sum(r[k] for r in group) for k in fields))
    else:
        parser.error("supply a folder or --smoke executable")
