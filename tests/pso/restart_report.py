"""Audit paired restart trials, including charges for coordinate probes."""
import argparse
from pathlib import Path
from statistics import median

import restarts as study
from compare import require, write
from extended import read
from landscape_report import audit, load, report
from race import run

COUNTERS = ("resets", "jumps", "gains")


def validate(d, method, rows, f, timed):
    solver, policy = method.split("/")
    audit(d, solver, rows, f, timed)
    previous = (0, 0, 0)
    for r in sorted(rows, key=lambda x: int(x["calls"])):
        n = int(r["calls"])
        counts = tuple(int(r[k]) for k in COUNTERS)
        require(all(a <= b for a, b in zip(previous, counts)), "counter regression")
        previous = counts
        resets, jumps, gains = counts
        require(not resets or policy != "base", "unexpected restart")
        require(gains <= jumps and resets*10000 + jumps <= n, "restart budget")
        if policy == "jump":
            require((resets-1)*2000 <= jumps <= resets*2000, "missing probes")
        else:
            require(not jumps, "unexpected probes")


def results(folder):
    data = load(folder, design=study, validate=validate)
    summary, pairs = report(data, study.FUNCTIONS, study.SEEDS, study.METHODS)
    for row in summary:
        f, d, m = row["function"], row["dim"], row["method"]
        mark = row["unit"], row["limit"]
        groups = [data[f, d, seed, m][mark] for seed in study.SEEDS]
        for k in COUNTERS:
            row["median_"+k] = median(median(int(r[k]) for r in group) for group in groups)
        if mark[0] == "calls":
            for seed, (r,) in zip(study.SEEDS, groups):
                if not int(r["resets"]):
                    base = m.split("/")[0]+"/base"
                    ref = data[f, d, seed, base][mark][0]
                    require(r["point"] == ref["point"], "drift before restart")
    return summary, pairs


def smoke(exe):
    for solver in study.SOLVERS:
        ref = run(exe, "", 20, 152, solver, "schwefel")
        for policy in study.POLICIES:
            m = solver+"/"+policy
            rows = study.trial(exe, 20, 152, m, "schwefel", False)
            validate(20, m, rows, "schwefel", False)
            if policy == "base":
                require([r["point"] for r in rows[:4]] == [r["point"] for r in ref[:4]],
                        "baseline replay")
            else:
                require(int(rows[3]["resets"]) > 0, "restart not exercised")
                if policy == "jump":
                    require(int(rows[3]["gains"]) > 0, "no coordinate improvement")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path, nargs="?")
    parser.add_argument("--summary", type=Path)
    parser.add_argument("--smoke")
    args = parser.parse_args()
    if args.smoke:
        smoke(args.smoke)
    elif args.folder:
        summary, pairs = results(args.folder)
        for name, records in (("summary.csv", summary), ("pairs.csv", pairs)):
            if args.summary:
                write(args.summary/name, records)
            else:
                require(read(args.folder/name) ==
                        [{k: str(v) for k, v in r.items()} for r in records], name)
        print(len(summary), "summary rows and", len(pairs), "paired comparisons")
    else:
        parser.error("supply a folder or --smoke executable")
