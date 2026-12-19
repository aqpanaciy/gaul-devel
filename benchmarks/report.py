"""Generate statistical tables and a Markdown report from compact evidence only."""
import argparse
from collections import Counter, defaultdict
from itertools import combinations
import math
from pathlib import Path
import random
from statistics import mean, median, stdev

from compact import HITS, QUALITY, SETS, inventory, load, require
from multi.collect import table
from run import file_hash, write_json
from series import plan

BOOTSTRAP = 185301
RESAMPLES = 10000
BINARY = ("onemax", "leadingones", "royalroad8", "trap5")
TARGETS = ("1e-2", "1e-4", "1e-6")


def wilson(hits, n):
    if not n:
        return None, None, None
    z = 1.959964
    p = hits/n
    center = (hits + z*z/2)/(n+z*z)
    half = z*math.sqrt(hits*(1-p)+z*z/4)/(n+z*z)
    return p, center-half if hits else 0., center+half if hits < n else 1.


def distribution(values):
    return dict(n=len(values), median=median(values) if values else None,
                mean=mean(values) if values else None,
                sd=stdev(values) if len(values) > 1 else None,
                minimum=min(values, default=None), maximum=max(values, default=None))


def success(rows, key):
    hits = [int(r[key]) for r in rows if r[key]]
    miss_cost = sum(int(r["calls"]) for r in rows if not r[key])
    rate, low, high = wilson(len(hits), len(rows))
    return dict(hits=len(hits), rate=rate, low95=low, high95=high,
                ert=(sum(hits)+miss_cost)/len(hits) if hits else None,
                **{"hit_"+k: v for k, v in distribution(hits).items()})


def paired(delta):
    """Resample independent pairs. Positive changes favor the second method."""
    n = len(delta)
    low = high = None
    if n > 1:
        rng = random.Random(BOOTSTRAP)
        samples = sorted(median(rng.choices(delta, k=n)) for _ in range(RESAMPLES))
        low, high = samples[249], samples[9749]
    return dict(pairs=n, wins=sum(d > 0 for d in delta), ties=delta.count(0),
                gain=median(delta) if delta else None, low95=low, high95=high)


def compare(task, size, a, b, groups, include_time=True):
    first, second = (groups[task, size, m] for m in (a, b))
    right = {r["seed"]: r for r in second}
    pairs = []
    for x in first:
        y = right[x["seed"]]
        if x["status"] == y["status"] == "budget":
            require(x["initial"] and x["initial"] == y["initial"],
                    f"unpaired initial populations for {task} {size} {a} {b} {x['seed']}")
            pairs.append((x, y))
    metrics = ["seconds"] if include_time else []
    if task.startswith("zdt"):
        metrics.extend(f"{kind}_{metric}" for kind in SETS for metric in ("igd", "hv"))
    else:
        metrics.extend(["error", "first_hit"])
    for metric in metrics:
        matched = [(x, y) for x, y in pairs if x[metric] and y[metric]]
        sign = -1 if metric.endswith("_hv") else 1
        left = [float(x[metric]) for x, _ in matched]
        delta = [sign*(v-float(y[metric])) for v, (_, y) in zip(left, matched)]
        result = paired(delta)
        threshold = None
        signal = "insufficient"
        if left:
            baseline = median(left)
            if metric in ("seconds", "first_hit"):
                threshold = .1*baseline
            elif metric == "error":
                threshold = max(1 if task in BINARY else 1e-6, .1*baseline)
            else:
                threshold = .0001
            if len(left) > 1:
                signal = ("gain" if result["low95"] >= threshold and result["low95"] > 0
                          else "loss" if result["high95"] <= -threshold and result["high95"] < 0
                          else "inconclusive")
        yield dict(task=task, size=size, baseline=a, alternative=b, metric=metric,
                   **result, threshold=threshold, signal=signal)


def summarize(meta, data):
    groups = defaultdict(list)
    for r in data:
        groups[r["task"], int(r["instance"]), r["method"]].append(r)
    summaries, metrics, effects = [], [], []
    methods = defaultdict(list)
    for task, size, method in meta["plan"]["cells"]:
        methods[task, size].append(method)
        runs = groups[task, size, method]
        valid = [r for r in runs if r["status"] == "budget"]
        common = dict(task=task, size=size, method=method, total=len(runs), valid=len(valid),
                      invalid=len(runs)-len(valid), resource=sum(r["status"] == "resource" for r in runs))
        targets = [(str(size), "first_hit")] if task in BINARY else list(zip(TARGETS, HITS))
        if task.startswith("zdt"):
            targets = []
        for target, key in targets:
            summaries.append(dict(**common, target=target, **success(valid, key)))
        keys = ["calls", "seconds", "diversity", "peak_bytes"]
        if targets:
            keys.append("error")
        else:
            keys.extend(f"{kind}_{k}" for kind in SETS for k in QUALITY)
            keys.append("survivor_calls")
        for key in keys:
            metrics.append(dict(**common, metric=key,
                                **distribution([float(r[key]) for r in valid if r[key]])))
        # Capacity planning includes the CLI and every failed attempt.
        metrics.append(dict(**common, metric="elapsed_all",
                            **distribution([float(r["elapsed"]) for r in runs])))
    for (task, size), variants in methods.items():
        for a, b in combinations(variants, 2):
            effects.extend(compare(task, size, a, b, groups, "concurrency" not in meta))
    return summaries, metrics, effects


def projections(grid, metrics):
    if grid["profile"] != "pilot":
        return []
    durations = {(r["task"], r["size"], r["method"]): r
                 for r in metrics if r["metric"] == "elapsed_all"}
    result = []
    for profile in ("regression", "research"):
        target = plan(profile)
        cells = [durations[tuple(cell)] for cell in target["cells"]]
        n = len(target["seeds"])
        result.append(dict(profile=profile, cells=len(cells), seeds=n, trials=len(cells)*n,
                           **{key: math.fsum(c[key] for c in cells)*n
                              for key in ("minimum", "median", "mean", "maximum")}))
    return result


def fmt(x):
    return "—" if x is None else f"{x:.6g}"


def markdown(meta, data, summaries, metrics, effects, costs):
    grid, env = meta["plan"], meta["environment"]
    invalid = Counter(r["status"] for r in data if r["status"] != "budget")
    lines = ["# GAUL Benchmark Suite statistics", "",
             f"Profile {grid['profile']}, {len(grid['cells'])} configurations, "
             f"seeds {grid['seeds'][0]} through {grid['seeds'][-1]}, {grid['budget']} calls per trial.",
             f"Source {env['source'] or 'unknown'}, {env['compiler']} {env['build']} "
             f"({env['flags']}), {env['platform']}, {env['cpu']}.",
             f"Of {len(data)} trials, {len(data)-sum(invalid.values())} completed. "
             "Excluded outcomes " + (", ".join(f"{k} ({v})" for k,v in sorted(invalid.items())) or "none") + ".",
             "Run IDs and failure reasons remain in the compact input. "
             "Only completed fixed-budget runs enter quality and worker timing estimates.", ""]
    if "concurrency" in meta:
        lines.extend(["## Concurrent quality trials", "",
                      f"Up to {meta['concurrency']['jobs']} separate single-threaded workers ran at once. "
                      "Timing samples are retained for diagnosis only. "
                      "Elapsed times are excluded from paired comparisons."])
    else:
        lines.extend(["## Serial cost", "",
                      f"Worker time including startup and event output sums to "
                      f"{sum(float(r['seconds']) for r in data):.2f} s. "
                      f"Total CLI time including analysis and failed attempts is "
                      f"{sum(float(r['elapsed']) for r in data):.2f} s."])
    if costs:
        lines.extend(["", "Projected seconds use per-cell CLI means on this machine. "
                      "Extremes sum the observed cell minima and maxima and give scenarios only. "
                      "Resource failures may make the projection optimistic for a corrected solver.",
                      "", "| Profile | Trials | Mean-based seconds | Min to max scenario |",
                      "| --- | ---: | ---: | ---: |"])
        for c in costs:
            lines.append(f"| {c['profile']} | {c['trials']} | {c['mean']:.1f} | "
                         f"{c['minimum']:.1f} to {c['maximum']:.1f} |")
    lines.extend(["", "## Target attainment", "",
                  "Binary targets are scores. Real targets are upper bounds on absolute error. "
                  "Intervals use Wilson 95%. Hit costs use successful trials only. "
                  "ERT charges misses at actual calls. A dash indicates missing data.",
                  "", "| Task | Size | Method | Target | Hits / valid | Rate [95%] | Median hit | ERT |",
                  "| --- | ---: | --- | ---: | ---: | ---: | ---: | ---: |"])
    for r in summaries:
        rate = (f"{r['rate']:.3f} [{r['low95']:.3f}, {r['high95']:.3f}]" if r["valid"] else "—")
        ert = "not reached" if r["valid"] and not r["hits"] else fmt(r["ert"])
        lines.append(f"| {r['task']} | {r['size']} | {r['method']} | {r['target']} | "
                     f"{r['hits']} / {r['valid']} | {rate} | {fmt(r['hit_median'])} | {ert} |")
    lines.extend(["", "## Front quality", "",
                  "Medians at the final budget. The last completed population can precede "
                  "the final archive. See distributions.csv for survivor calls, coverage, "
                  "segment Spread, errors, diversity, sample SD and ranges.",
                  "", "| Task | Method | Valid / total | Set | HV | GD | IGD | Covered |",
                  "| --- | --- | ---: | --- | ---: | ---: | ---: | ---: |"])
    fronts = defaultdict(dict)
    for r in metrics:
        kind, _, k = r["metric"].partition("_")
        if kind in SETS:
            fronts[r["task"], r["method"], r["valid"], r["total"], kind][k] = fmt(r["median"])
    for (task, method, valid, total, kind), values in fronts.items():
        lines.append(f"| {task} | {method} | {valid} / {total} | {kind} | "
                     + " | ".join(values[k] for k in ("hv", "gd", "igd", "covered")) + " |")
    lines.extend(["", "## Paired effects", "",
                  f"Median paired gains use {RESAMPLES} bootstrap samples with seed {BOOTSTRAP}. "
                  "Higher HV and lower errors, costs and IGD favor the alternative. "
                  "Each pair has the same instance, seed and initial population hash. "
                  "First-hit comparisons require both methods to succeed. "
                  "A signal requires the whole percentile 95% interval beyond the practical "
                  "threshold. Use 10% of baseline median cost, 10% of baseline median error "
                  "with a floor of one bit or 1e-6 for real objectives, and 0.0001 for HV and IGD. "
                  "Treat these as exploratory screens and confirm independently. "
                  "See effects.csv for every pair including inconclusive comparisons.",
                  "", "| Task | Size | Baseline | Alternative | Metric | Pairs | Gain [95%] |",
                  "| --- | ---: | --- | --- | --- | ---: | ---: |"])
    for r in effects:
        if r["signal"] in ("gain", "loss"):
            lines.append(f"| {r['task']} | {r['size']} | {r['baseline']} | {r['alternative']} | "
                         f"{r['metric']} | {r['pairs']} | {fmt(r['gain'])} "
                         f"[{fmt(r['low95'])}, {fmt(r['high95'])}] |")
    if not any(r["signal"] in ("gain", "loss") for r in effects):
        lines.extend(["", "No paired signal passed the screen. A single pair has no interval."])
    lines.extend(["", "## Replay", "",
                  "From the repository root, use a fresh destination and the saved input directory.",
                  "", "```sh", "python3 -B benchmarks/report.py INPUT OUTPUT", "```", ""])
    return "\n".join(lines)


def report(folder, out):
    meta, data = load(folder)
    summaries, metrics, effects = summarize(meta, data)
    costs = projections(meta["plan"], metrics)
    text = markdown(meta, data, summaries, metrics, effects, costs)
    out.mkdir(parents=True, exist_ok=False)
    write_json(out/"manifest.json", dict(schema="gaul-statistics-v1",
               input_sha256=file_hash(folder/"SHA256SUMS"), bootstrap_seed=BOOTSTRAP,
               resamples=RESAMPLES, profile=meta["plan"]["profile"]))
    table(out/"summary.csv", summaries)
    table(out/"distributions.csv", metrics)
    table(out/"effects.csv", effects)
    if costs:
        table(out/"costs.csv", costs)
    (out/"report.md").write_bytes(text.encode())
    (out/"SHA256SUMS").write_bytes(inventory(out).encode())


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path)
    parser.add_argument("out", type=Path)
    args = parser.parse_args()
    report(args.folder, args.out)
