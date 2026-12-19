"""Measure paired fitness workloads with the four independent K4 workers."""
import argparse
import csv
import hashlib
import json
import platform
import statistics
import subprocess
import sys
from pathlib import Path

CASES = ["onemax", "rescore", "reject", "climb", "rosenbrock", "zdt3"]
MODES = ["clean", "counts", "phases", "trace"]
BINS = ["initial", "offspring", "rescore", "rejected", "local"]
SEEDS = [12345678, 12450407, 12555136]


def check(test, why):
    if not test:
        raise ValueError(why)


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def write(path, rows):
    with path.open("w", newline="", encoding="utf-8") as stream:
        writer = csv.DictWriter(stream, fieldnames=list(rows[0]), lineterminator="\n")
        writer.writeheader()
        writer.writerows(rows)


def run(workers, case, n, seed, delay):
    key = dict(case=case, n=n, seed=seed, sin=delay)
    rows = {}
    for mode, worker in workers.items():
        cmd = [worker, str(n), str(seed), str(CASES.index(case)), str(delay)]
        output = subprocess.check_output(cmd, text=True, timeout=180).splitlines()
        fields = output[-1].split(",")
        check(fields[0] == "run" and len(fields) == 16, output)
        rows[mode] = fields
        if mode == "trace":
            trace = []
            for line in output[:-1]:
                mark, gen, size, calls, state, history, rng = line.split(",")
                check(mark == "trace" and int(gen) == len(trace), line)
                trace.append(dict(key, generation=int(gen), size=int(size), calls=int(calls),
                                  population=state, evaluations=history, rng=rng))
    clean, counts, phases, traced = (rows[m] for m in MODES)
    check(all(r[1:4] == clean[1:4] for r in rows.values()), key)
    check(counts[6::2] == phases[6::2] == traced[6::2], key)
    check(len(trace) == 4 + (case == "climb") and trace[-1]["population"] == clean[3], key)
    total = int(clean[2])
    amounts = list(map(int, phases[6::2]))
    times = list(map(float, phases[7::2]))
    expected = [n, 57*n//10, 3*n if case == "rescore" else 0, 0, n if case == "climb" else 0]
    if case == "reject":
        expected[3] = expected[1]//10
        expected[1] -= expected[3]
    check(amounts == expected and sum(amounts) == total == trace[-1]["calls"], (key, amounts))
    check(all(r["calls"] == n + min(r["generation"], 3)*(19*n//10 + expected[2]//3)
              + (n if r["generation"] == 4 else 0) for r in trace), key)
    check(all(t >= 0 and (c or not t) for c, t in zip(amounts, times)), key)
    elapsed, clock = float(phases[4]), float(phases[5])
    raw = sum(times)
    check(0 < raw <= elapsed and float(clean[4]) > 0, key)
    # Estimate the clock interval inside each timed callback. Preserve raw samples.
    fitness = raw - total*clock
    ms = float(clean[4])
    check(0 < fitness <= elapsed, (key, "invalid clock calibration", fitness, elapsed))
    result = dict(key, calls=total, final=clean[3], clean_ms=ms, counts_ms=float(counts[4]),
                  phases_ms=elapsed, trace_ms=float(traced[4]), clock_ms=clock,
                  raw_ms=round(raw, 9), fitness_ms=round(fitness, 9), rest_ms=round(elapsed-fitness, 9),
                  fitness_pct=round(100*fitness/elapsed, 5), evaluations_s=round(1000*total/ms, 2),
                  ms_generation=round(ms/3, 6) if case != "climb" else "")
    bins = [dict(key, phase=b, calls=c, raw_ms=t, clock_adjusted_ms=round(t-c*clock, 9))
            for b, c, t in zip(BINS, amounts, times)]
    return result, bins, trace


def summarise(runs):
    summary = []
    medians = {}
    for case, n, delay in sorted({(r["case"], r["n"], r["sin"]) for r in runs}):
        rows = [r for r in runs if (r["case"], r["n"], r["sin"]) == (case, n, delay)]
        def median(field):
            return statistics.median(r[field] for r in rows)
        ms = medians[case, n, delay] = median("clean_ms")
        previous = medians.get((case, n/2, delay))
        ratios = [r["clean_ms"]/next(x["clean_ms"] for x in runs
                  if x["case"] == case and x["n"] == n and x["seed"] == r["seed"] and not x["sin"])
                  for r in rows]
        summary.append(dict(case=case, n=n, sin=delay, calls=rows[0]["calls"],
                            median_ms=ms, min_ms=min(r["clean_ms"] for r in rows),
                            max_ms=max(r["clean_ms"] for r in rows),
                            fitness_pct=median("fitness_pct"), rest_pct=round(100-median("fitness_pct"), 5),
                            paired_ratio=round(statistics.median(ratios), 4),
                            doubling=round(ms/previous, 4) if previous else "",
                            phases_ratio=round(median("phases_ms")/ms, 4)))
    return summary


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("build", type=Path)
    parser.add_argument("out", type=Path)
    parser.add_argument("--revision", required=True)
    parser.add_argument("--cpu", default=platform.processor() or platform.machine())
    parser.add_argument("--sizes", nargs="+", type=int, default=[100, 500, 1000, 2000, 5000])
    parser.add_argument("--case", choices=CASES)
    parser.add_argument("--seed", type=int)
    args = parser.parse_args()
    out = args.out
    out.mkdir(parents=True)
    workers = {m: (args.build / ("k4_" + m + (".exe" if sys.platform == "win32" else ""))).resolve()
               for m in MODES}
    runs, counters, traces = [], [], []
    seeds = [args.seed] if args.seed is not None else SEEDS
    for n in sorted(set(args.sizes)):
        for case in ([args.case] if args.case else CASES if n <= 2000 else ["onemax"]):
            print(n, case, flush=True)
            for i, seed in enumerate(seeds):
                reference = None
                for delay in ([256, 0] if i % 2 else [0, 256]):
                    result, bins, trace = run(workers, case, n, seed, delay)
                    semantic = [{k: v for k, v in t.items() if k != "sin"} for t in trace]
                    check(reference is None or semantic == reference, (case, n, seed, "trajectory"))
                    reference = semantic
                    runs.append(result)
                    counters.extend(bins)
                    traces.extend(trace)
    summary = summarise(runs)
    for name, rows in (("runs", runs), ("counters", counters), ("trace", traces), ("summary", summary)):
        write(out / (name + ".csv"), rows)
    manifest = dict(schema="gaul-core-k4-v1", revision=args.revision, platform=platform.platform(),
                    cpu=args.cpu, compiler=(args.build / "compiler.txt").read_text().strip(),
                    workers={m: sha(w) for m, w in workers.items()}, seeds=seeds, threads=1,
                    rng="builtin", generations=3, crossover=0.9, mutation=0.1, warmup=False,
                    sizes={case: sorted({r["n"] for r in runs if r["case"] == case}) for case in CASES})
    (out / "manifest.json").write_bytes((json.dumps(manifest, indent=2) + "\n").encode())
    lines = ["# K4 fitness cost", "", manifest["compiler"], "",
             "| Case | N | Extra sin | Clean ms | Estimated fitness % | Remaining % |",
             "|---|---:|---:|---:|---:|---:|"]
    for row in summary:
        lines.append("| {case} | {n} | {sin} | {median_ms:.3f} | {fitness_pct:.2f} | {rest_pct:.2f} |".format(**row))
    (out / "report.md").write_bytes(("\n".join(lines) + "\n").encode())
    sums = "".join(f"{sha(p)}  {p.name}\n" for p in sorted(out.iterdir()))
    (out / "SHA256SUMS").write_bytes(sums.encode())


if __name__ == "__main__":
    main()
