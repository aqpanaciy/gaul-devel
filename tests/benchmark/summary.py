"""Validate complete legacy trials and rescore every recorded incumbent."""
import argparse
from collections import defaultdict
import csv
import hashlib
import json
import math
from pathlib import Path
from statistics import mean, median, stdev


def require(ok, message):
    if not ok:
        raise ValueError(message)


def rescore(name, point):
    if name.startswith("polynomial"):
        a, b, c, d = map(float, point.split())
        return -(abs(.75-a) + (.95-b)**2 + abs(.23-c)**3 + (.71-d)**4)
    require(set(point) <= {"0", "1"}, point)
    if name.startswith("onemax"):
        require(len(point) == 64, point)
        return point.count("1")
    require(len(point) == 240, point)
    ones = [point[j:j+8].count("1") for j in range(0, 240, 15)]
    score = sum(u if u <= 4 else 4-u if u < 8 else 0 for u in ones)*.02
    blocks = [u == 8 for u in ones]
    while any(blocks):
        score += 1 + .3*(sum(blocks)-1)
        blocks = [a and b for a, b in zip(blocks[::2], blocks[1::2])]
    return score


def wilson(hits, n):
    z = 1.959963984540054
    centre = (hits+z*z/2)/(n+z*z)
    radius = z*math.sqrt(hits*(1-hits/n)+z*z/4)/(n+z*z)
    return (0 if not hits else centre-radius, 1 if hits == n else centre+radius)


def read(folder, file):
    with (folder/file).open(newline="") as f:
        return list(csv.DictReader(f))


def validate(folder):
    config = (folder/"config.json").read_bytes()
    manifest = json.loads((folder/"manifest.json").read_bytes())
    require(hashlib.sha256(config).hexdigest() == manifest["config_sha256"], "config")
    cfg = json.loads(config)
    require(cfg["source"] == manifest["source"], "revision")
    drift = ["polynomial_ga", "polynomial_moga", "polynomial_sa"]
    release = cfg["profile"] == "release-1852-v1"
    require(release or cfg["profile"] == "legacy-pilot-v1", "unknown profile")
    require(manifest["range_controls"] == ([] if release else drift)
            and manifest["range_endpoints"] == [0, 2], "control definitions")
    configs = cfg["configurations"]
    for name in manifest["range_controls"]:
        configs[name+"_range"] = configs[name]
    seeds = [str(x) for x in manifest["seeds"]]
    require(manifest["seeds"] in [cfg["seeds"], cfg["seeds"][:1]], "seeds")
    expected = {(k, s) for k in configs for s in seeds}
    traces = defaultdict(list)
    for t in read(folder, "trace.csv"):
        key = t["configuration"], t["seed"]
        count, score = int(t["evaluations"]), float(t["best"])
        require(math.isfinite(score) and math.isclose(score, rescore(key[0], t["genome"]),
                rel_tol=1e-13, abs_tol=1e-14), (key, t))
        if release and key[0] in drift:
            require(all(0 <= float(x) <= 2 for x in t["genome"].split()), ("bounds", key))
        traces[key].append((count, score, t["genome"]))
    require(set(traces) == expected, "trace coverage")
    runs = {}
    for r in read(folder, "runs.csv"):
        name = r["configuration"]
        key = name, r["seed"]
        require(key in expected and key not in runs, key)
        trace = traces[key]
        n, score = int(r["evaluations"]), float(r["best"])
        goal = configs[name]["target"]
        require(0 < n <= cfg["cap"] and trace[0][0] == 1 and trace[-1][:2] == (n, score), key)
        require(all(a[0] < b[0] and a[1] <= b[1] for a, b in zip(trace, trace[1:])), key)
        require(set(range(1000, n+1, 1000)) <= {x[0] for x in trace}, key)
        targets = {"first_hit": goal}
        if goal < 0:
            targets.update(hit_1e_4=-1e-4, hit_1e_2=-1e-2)
        for column, target in targets.items():
            first = next((i for i, v, _ in trace if v >= target), 0)
            require(first == int(r[column]), (key, column))
        require(float(r["error"]) == max(0, max(0, goal)-score), key)
        bad = int(r["nonfinite"])
        if release:
            require(bad == 0, ("nonfinite release evaluation", key))
        require(0 <= int(r["extreme"]) <= bad <= n, key)
        require(0 < int(r["first_bad"]) <= n if bad else r["first_bad"] == "0", key)
        require(float(r["seconds"]) > 0 and math.isfinite(float(r["seconds"])), key)
        if r["diversity"]:
            value = float(r["diversity"])
            require(0 <= value and math.isfinite(value) and (goal < 0 or value <= 1), key)
        require(r["size"] or n == cfg["cap"], key)
        status = "nonfinite" if bad else "target" if int(r["first_hit"]) else "limit" if r["size"] else "budget"
        require(status == r["status"], key)
        runs[key] = r
    require(runs.keys() == expected, "run coverage")
    return runs, traces


def summarise(rows):
    ok = [r for r in rows if r["status"] != "nonfinite"]
    hits = [int(r["first_hit"]) for r in ok if int(r["first_hit"])]
    n, h = len(ok), len(hits)
    lo, hi = wilson(h, n) if n else ("", "")
    cost = sum(int(r["first_hit"]) or int(r["evaluations"]) for r in ok)
    result = dict(total=len(rows), invalid=len(rows)-n, valid=n, hits=h,
                  rate=h/n if n else "", low95=lo, high95=hi,
                  median_hit=median(hits) if h else "", ert=cost/h if h else "")
    for column in ("error", "evaluations", "seconds", "diversity", "first_hit"):
        sample = rows if column in ("seconds", "evaluations") else ok
        values = [float(r[column]) for r in sample if r[column] and
                  (column != "first_hit" or int(r[column]))]
        for op in (median, mean, stdev, min, max):
            result[column+"_"+op.__name__] = op(values) if len(values) >= (2 if op == stdev else 1) else ""
    return result


def compare(runs, traces, base):
    other, points = validate(base)
    for key, row in runs.items():
        require(traces[key] == points[key], ("trajectory", key))
        require(all(v == other[key][k] for k, v in row.items() if k != "seconds"), ("run", key))
    print(len(runs), "deterministic runs reproduced")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path)
    parser.add_argument("--reference", type=Path)
    args = parser.parse_args()
    runs, traces = validate(args.folder)
    if args.reference:
        for field in ("source", "sha256", "config_sha256", "range_controls", "range_endpoints"):
            require(json.loads((args.folder/"manifest.json").read_bytes())[field] ==
                    json.loads((args.reference/"manifest.json").read_bytes())[field], field)
        compare(runs, traces, args.reference)
    groups = defaultdict(list)
    for (name, seed), row in runs.items():
        groups[name].append(row)
    summary = [dict(configuration=k, **summarise(v)) for k, v in groups.items()]
    with (args.folder/"summary.csv").open("w", newline="") as f:
        writer = csv.DictWriter(f, fieldnames=list(summary[0]), lineterminator="\n")
        writer.writeheader()
        writer.writerows(summary)
    print(len(summary), "configurations,", len(runs), "runs,", sum(map(len, traces.values())), "points")
