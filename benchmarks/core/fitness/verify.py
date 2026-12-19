"""Audit K4 result bundles, including paired trajectories and disjoint accounting."""
import csv
import json
import sys
from pathlib import Path

from run import BINS, check, sha, summarise


def verify(directory):
    root = Path(directory)
    names = {"manifest.json", "report.md", "runs.csv", "trace.csv", "counters.csv", "summary.csv"}
    for line in (root / "SHA256SUMS").read_text().splitlines():
        digest, name = line.split()
        check(name in names and digest == sha(root / name), name)
        names.remove(name)
    check(not names, names)
    manifest = json.loads((root / "manifest.json").read_text())
    check(manifest["schema"] == "gaul-core-k4-v1", "schema")
    expected = {(case, n, seed, delay) for case, sizes in manifest["sizes"].items()
                for n in sizes for seed in manifest["seeds"] for delay in (0, 256)}

    def table(name):
        with (root / (name + ".csv")).open(newline="") as stream:
            return list(csv.DictReader(stream))

    def key(row):
        return row["case"], int(row["n"]), int(row["seed"]), int(row["sin"])

    runs = table("runs")
    check(len(runs) == len(expected) and set(map(key, runs)) == expected, "runs")
    bins = {k: {} for k in expected}
    for r in table("counters"):
        phases = bins[key(r)]
        check(r["phase"] not in phases, r)
        phases[r["phase"]] = r
    traces = {k: [] for k in expected}
    for r in table("trace"):
        traces[key(r)].append(tuple(r[f] for f in ("generation", "size", "calls", "population",
                                                   "evaluations", "rng")))
    for r in runs:
        k = case, n, seed, delay = key(r)
        group = bins[k]
        check(set(group) == set(BINS), k)
        check(sum(int(b["calls"]) for b in group.values()) == int(r["calls"]), k)
        for field, column in (("raw_ms", "raw_ms"), ("clock_adjusted_ms", "fitness_ms")):
            check(abs(sum(float(b[field]) for b in group.values()) - float(r[column])) < 1e-7, k)
        check(abs(float(r["fitness_ms"]) + float(r["rest_ms"]) - float(r["phases_ms"])) < 1e-7, k)
        check(abs(float(r["fitness_pct"]) - 100*float(r["fitness_ms"])/float(r["phases_ms"])) < 1e-4, k)
        trace = traces[k]
        check(trace == traces[case, n, seed, 256-delay], k)
        check([int(t[0]) for t in trace] == list(range(4 + (case == "climb"))), k)
        check(trace[-1][2:4] == (r["calls"], r["final"]), k)
        for f in ("n", "sin", "seed", "calls"):
            r[f] = int(r[f])
        for f in ("clean_ms", "fitness_pct", "phases_ms"):
            r[f] = float(r[f])
    check(table("summary") == [{f: str(v) for f, v in r.items()} for r in summarise(runs)], "summary")
    print(root, len(runs), "runs,", sum(map(len, traces.values())), "checkpoints OK")
    return traces


if __name__ == "__main__":
    baseline = verify(sys.argv[1])
    for directory in sys.argv[2:]:
        other = verify(directory)
        check(baseline.keys() == other.keys(), "different matrices")
        for case in sorted({k[0] for k in baseline}):
            keys = [k for k in baseline if k[0] == case]
            matches = sum(baseline[k] == other[k] for k in keys)
            print(case, matches, "/", len(keys), "exact cross-platform traces")
            if case not in ("rosenbrock", "zdt3"):
                check(matches == len(keys), case)
