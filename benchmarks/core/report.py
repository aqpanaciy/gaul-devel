"""Validate and summarise K1 trials independently of the v1 quality schema."""
import argparse
import csv
from collections import defaultdict
import json
import math
from pathlib import Path
from statistics import median

from run import PHASES, digest

KEY = ("n", "generations", "seed", "mode")
OUTCOME = ("done", "size", "best", "genome", "calls")
COUNTERS = ("lookups", "slots", "shifts", "removed")


def require(ok, message):
    if not ok:
        raise ValueError(message)


def validate(meta, rows):
    require(meta["schema"] == "gaul-core-k1-v1", "unknown study schema")
    keys = [tuple(row[k] for k in KEY) for row in rows]
    require(keys == list(map(tuple, meta["matrix"])) and len(set(keys)) == len(keys),
            "missing, reordered or duplicate trials")
    results = {}
    timeouts = set()
    for r in rows:
        n, g, seed, mode = (r[k] for k in KEY)
        label = f"{n}-{g}-{seed}-{mode}"
        require(label == r["id"], "invalid trial ID")
        if r["status"] == "timeout":
            require(n >= 50000 and r["elapsed"] >= meta["large_seconds"], label)
            timeouts.add(n)
            continue
        if r["status"] == "skipped_after_timeout":
            require(n in timeouts and mode == "phases", label)
            continue
        require(r["status"] == "ok", f"{label} failed: {r['status']}")
        calls = n + g * (19*n//10)
        require(int(r["size"]) == n and int(r["done"]) == g and int(r["calls"]) == calls,
                f"{label} population or evaluation budget")
        require(bin(int(r["genome"], 16)).count("1") == int(r["best"]), label)
        outcome = tuple(r[k] for k in OUTCOME)
        require(results.setdefault((n, g, seed), outcome) == outcome, f"{label} result mismatch")
        require(0 < float(r["total"]) < math.inf and int(r["peak_bytes"]) > 0, label)
        if mode == "phases":
            times = [float(r[k]) for k in PHASES]
            require(all(t > 0 for t in times) and sum(times) <= float(r["total"])+1e-6,
                    f"{label} phase accounting")
        if mode == "counts":
            require(int(r["removed"]) == calls and int(r["shifts"]) == g*n*(19*n//10)
                    and int(r["slots"]) >= int(r["lookups"]) >= 2*calls, f"{label} counters")
        if mode == "trace":
            require(len(r["trace"]) == g+1, label)
            for i, (generation, size, evaluations, pop, rng) in enumerate(r["trace"]):
                require([int(generation), int(size), int(evaluations)] == [i, n, n+i*(19*n//10)]
                        and len(pop) == len(rng) == 16, f"{label} snapshot {i}")
    return results


def table(path, rows, fields):
    with path.open("x", encoding="utf8", newline="") as out:
        writer = csv.DictWriter(out, fieldnames=fields, extrasaction="ignore", lineterminator="\n")
        writer.writeheader()
        writer.writerows(rows)


def phases(r):
    times = {k: float(r[k]) for k in PHASES}
    times["residual"] = float(r["total"]) - sum(times.values())
    for k, elapsed in times.items():
        calls = 1 if k in PHASES[:5] else r["generations"]
        yield dict(id=r["id"], phase=k, ms=elapsed, percent=100*elapsed/float(r["total"]),
                   calls=calls if k != "residual" else "")


def summary(rows):
    groups = defaultdict(dict)
    for r in rows:
        if r["status"] == "ok":
            groups[r["n"], r["generations"], r["mode"]][r["seed"]] = float(r["total"])
    for (n, g, mode), samples in groups.items():
        values = list(samples.values())
        ms = median(values)
        base = groups.get((n, g, "clean"), {})
        paired = [value/base[s] for s, value in samples.items() if s in base]
        half = groups.get((n//2, g, mode), {})
        yield dict(n=n, generations=g, mode=mode, seeds=len(values), median_ms=ms,
                   min_ms=min(values), max_ms=max(values), ms_per_generation=ms/g,
                   calls_per_second=(n+g*(19*n//10))*1000/ms,
                   paired_ratio=median(paired) if paired else "",
                   ratio_of_medians=ms/median(base[s] for s in samples) if len(paired)==len(samples) else "",
                   doubling=ms/median(half.values()) if half and half.keys()==samples.keys() else "")


def process(folder, out, retry=None):
    meta = json.loads((folder/"manifest.json").read_bytes())
    rows = [json.loads(line) for line in (folder/"raw.jsonl").read_bytes().splitlines()]
    outcomes = validate(meta, rows)
    if retry:
        meta["retries"] = []
        for mode in ("clean", "phases"):
            extra = retry/mode/folder.name
            config = json.loads((extra/"manifest.json").read_bytes())
            sample, = [json.loads(line) for line in (extra/"raw.jsonl").read_bytes().splitlines()]
            values = validate(config, [sample])
            require(config["revision"] == meta["revision"] and config["builds"][mode] == meta["builds"][mode]
                    and sample["mode"] == mode and config["large_seconds"] > meta["large_seconds"]
                    and any(r["id"] == sample["id"] and r["status"] in ("timeout", "skipped_after_timeout")
                            for r in rows), "incompatible retry")
            for key, value in values.items():
                require(outcomes.setdefault(key, value) == value, f"retry mismatch {key}")
            sample["id"] += "-retry"
            rows.append(sample)
            meta["retries"].append(dict(id=sample["id"], command=["run.py", "BUILD", "RAW", *config["command"][3:]],
                                        raw_sha256=digest(extra/"raw.jsonl")))
    out.mkdir(parents=True, exist_ok=False)
    for build in meta["builds"].values():
        del build["exe"]
    meta["command"] = ["run.py", "BUILD", "RAW", *meta["command"][3:]]
    meta["raw_sha256"] = digest(folder/"raw.jsonl")
    (out/"manifest.json").write_bytes((json.dumps(meta, indent=2)+"\n").encode())
    ok = [r for r in rows if r["status"] == "ok"]
    table(out/"runs.csv", rows, ["id", *KEY, "status", *OUTCOME, "total", "peak_bytes", "elapsed"])
    parts = [p for r in ok if r["mode"] == "phases" for p in phases(r)]
    table(out/"phases.csv", parts, ["id", "phase", "ms", "percent", "calls"])
    table(out/"counters.csv", [r for r in ok if r["mode"] == "counts"], ["id", *COUNTERS])
    traces = {(r["id"], i): t for r in ok for i,t in enumerate(r["trace"])}
    table(out/"trace.csv", [dict(id=k[0], generation=t[0], size=t[1], calls=t[2],
                                population=t[3], rng=t[4]) for k,t in traces.items()],
          ["id", "generation", "size", "calls", "population", "rng"])
    stats = list(summary(rows))
    table(out/"summary.csv", stats, list(stats[0]) if stats else ["n", "generations", "mode"])
    return outcomes, traces, rows, stats, parts


def plot(out, series):
    """Logarithmic axes. Draw only completed clean three-generation measurements."""
    from html import escape
    colors = ("#00796b", "#af4826", "#315dae", "#7d4291")
    svg = ['<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 820 440">',
           '<rect width="820" height="440" fill="white"/>',
           '<g font-family="sans-serif" font-size="14" fill="#25364b">',
           '<text x="30" y="30" font-size="19">OneMax 64 · Three generations · Median elapsed ms</text>']
    def x(n):
        return 95 + 680*math.log10(n/100)/3

    def y(t):
        return 380 - 60*math.log10(t)

    for t in (1, 10, 100, 1000, 10000, 100000):
        pos = y(t)
        svg.append(f'<path d="M90 {pos}h690" stroke="#d3dae0"/>')
        svg.append(f'<text x="80" y="{pos+5}" text-anchor="end">{t:,}</text>')
    for n in (100, 1000, 5000, 10000, 20000, 50000, 100000):
        svg.append(f'<text x="{x(n)}" y="405" text-anchor="middle">{n:,}</text>')
    svg.append('<text x="435" y="431" text-anchor="middle">Population size</text>')
    for i, (name, points) in enumerate(series.items()):
        color = colors[i % len(colors)]
        svg.append(f'<text x="{95+150*i}" y="59" fill="{color}">{escape(name)}</text>')
        path = " ".join(f"{x(n)},{y(t)}" for n,t in sorted(points))
        svg.append(f'<polyline points="{path}" fill="none" stroke="{color}" stroke-width="2"/>')
        for n,t in points:
            svg.append(f'<circle cx="{x(n)}" cy="{y(t)}" r="4" fill="{color}">'
                       f'<title>{escape(name)} N={n}, {t:.3f} ms</title></circle>')
    (out/"scaling.svg").write_bytes(("\n".join(svg)+"\n</g></svg>\n").encode())


def report(out, inputs, retry=None):
    series = {}
    results = {}
    snapshots = {}
    lines = ["# Sequential OneMax scaling", "",
             "Elapsed milliseconds include creation and destruction. The range spans seeds.",
             "Shares use pooled phase time divided by pooled instrumented totals.", ""]
    for folder in inputs:
        name = folder.name
        observed, trace, rows, stats, parts = process(folder, out/name, retry)
        points = [(s["n"], s["median_ms"]) for s in stats
                  if s["mode"] == "clean" and s["generations"] == 3]
        if points:
            series[name] = points
        for key, value in observed.items():
            require(results.setdefault(key, value) == value, f"{name} outcome {key}")
        for key, value in trace.items():
            require(snapshots.setdefault(key, value) == value, f"{name} trace {key}")
        lines += [f"## {name}", "", "| N | G | Seeds | Median ms | Range ms | Calls/s | T(2N)/T(N) |",
                  "| ---: | ---: | ---: | ---: | ---: | ---: | ---: |"]
        for s in stats:
            if s["mode"] == "clean":
                growth = f"{s['doubling']:.2f}" if s["doubling"] else "-"
                lines.append(f"| {s['n']} | {s['generations']} | {s['seeds']} | {s['median_ms']:.3f} | "
                             f"{s['min_ms']:.3f} to {s['max_ms']:.3f} | {s['calls_per_second']:.0f} | {growth} |")
        lines += ["", "| N | G | " + " | ".join(PHASES+["residual"]) + " |",
                  "|" + " ---: |"*(len(PHASES)+3)]
        for s in stats:
            if s["mode"] != "phases":
                continue
            prefix = f"{s['n']}-{s['generations']}-"
            totals = defaultdict(float)
            for p in parts:
                if p["id"].startswith(prefix):
                    totals[p["phase"]] += p["ms"]
            total = sum(totals.values())
            lines.append(f"| {s['n']} | {s['generations']} | " +
                         " | ".join(f"{100*t/total:.4f}%" for t in totals.values()) + " |")
        lines.append("")
        for r in rows:
            if r["status"] != "ok":
                lines.append(f"- {r['id']} — {r['status']}")
        lines.append("")
    (out/"report.md").write_bytes(("\n".join(lines).strip()+"\n").encode())
    if series:
        plot(out, series)
    files = sorted(p for p in out.rglob("*") if p.is_file())
    sums = "".join(f"{digest(p)}  {p.relative_to(out).as_posix()}\n" for p in files)
    (out/"SHA256SUMS").write_bytes(sums.encode())


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("out", type=Path)
    parser.add_argument("inputs", type=Path, nargs="+")
    parser.add_argument("--retry", type=Path, help="directory with clean and phases reruns")
    args = parser.parse_args()
    args.out.mkdir(parents=True, exist_ok=False)
    report(args.out, args.inputs, args.retry)
