"""Run clean and instrumented K3 workers, checking every phase before reporting."""
import argparse
import csv
import hashlib
import json
import os
import platform
import statistics
import subprocess
from pathlib import Path

TRACE = "phase size capacity deaths messages evaluations digest".split()
COUNTS = ("id_calls id_slots rank_calls rank_slots free_calls free_slots shifts sentinels "
          "logical_bytes growths allocs reallocs frees requested peak live").split()
PHASES = "create grow rank address id batch empty refill reuse destroy restart silent verbose end".split()
SEEDS = [12345678, 12450407, 12555136]


def check(condition, reason):
    if not condition:
        raise ValueError(reason)


def invoke(worker, n, seed, counts):
    fields = TRACE + ["ms"] + (COUNTS if counts else ["process_peak"])
    proc = subprocess.run([worker, str(n), str(seed)], stdout=subprocess.DEVNULL,
                          stderr=subprocess.PIPE, timeout=180)
    check(proc.returncode == 0, proc.stderr)
    rows = {}
    for line in proc.stderr.decode().splitlines():
        values = line.split(",")
        check(len(fields) == len(values) and values[0] not in rows, line)
        rows[values[0]] = dict(zip(fields, values))
    check(set(rows) == set(PHASES), rows.keys())
    check(int(rows["silent"]["evaluations"]) > 0 and
          rows["silent"]["evaluations"] == rows["verbose"]["evaluations"], "work")
    for group in (("rank", "address", "id"), ("silent", "verbose"),
                  ("grow", "restart"), ("refill", "reuse")):
        check(len({rows[k]["digest"] for k in group}) == 1, group)
    if counts:
        a = {k: {f: int(row[f]) for f in COUNTS} for k, row in rows.items()}
        for k in ("rank", "address", "id"):
            check(a[k]["shifts"] == n * (n - 1) // 4, k)
            check(a[k]["sentinels"] == (n // 2 if k == "id" else 0), k)
            check(a[k]["rank_slots"] == (0 if k == "rank" else n//2 * (n//4 + 1)), k)
            check(a[k]["id_calls"] == (0 if k == "id" else n), k)
        check(a["batch"]["shifts"] == 0 and a["batch"]["id_calls"] == n, "batch")
        check(a["grow"]["growths"] > 0 and not a["refill"]["growths"], "capacity")
        check(a["reuse"]["free_slots"] == n//2, "reuse")
        check(a["end"]["live"] == a["destroy"]["live"] == 0, "retained payload")
    return rows


def faults(worker):
    for case in range(4):
        proc = subprocess.run([worker, str(case)], capture_output=True, timeout=10)
        if case == 3:
            check(proc.returncode == 0, proc.stderr)
        else:
            diagnostic = b"Memory reallocation of" if case else b"Memory allocation of"
            check(proc.returncode == 1 and diagnostic in proc.stdout, (case, proc.stdout))


def write(path, rows):
    with path.open("w", newline="", encoding="utf-8") as stream:
        writer = csv.DictWriter(stream, fieldnames=list(rows[0]), lineterminator="\n")
        writer.writeheader()
        writer.writerows(rows)


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("build", type=Path)
    parser.add_argument("out", type=Path)
    parser.add_argument("--revision", required=True, help="GAUL source commit")
    parser.add_argument("--cpu", default=platform.processor() or platform.machine())
    parser.add_argument("--sizes", nargs="+", type=int, default=[100, 1000, 2000, 5000, 10000])
    args = parser.parse_args()
    out = args.out
    out.mkdir(parents=True)
    name = "entities.exe" if os.name == "nt" else "entities"
    clean, probe = [(args.build / mode / name).resolve() for mode in ("OFF", "ON")]
    compiler, other = [(w.parent / "compiler.txt").read_text().strip() for w in (clean, probe)]
    check(compiler == other, "compiler mismatch")
    faults(probe)
    runs, counters, traces, summary = [], [], [], []
    medians = {}
    report = ["# K3 entity lifecycle", "", compiler, "",
              "All phase fingerprints and four fault cases passed.", "",
              "| N | Phase | Median ms | T(N)/T(N/2) |", "|---:|---|---:|---:|"]
    for n in sorted(set(args.sizes)):
        print(n, flush=True)
        for seed in SEEDS:
            timing = invoke(clean, n, seed, False)
            counts = invoke(probe, n, seed, True)
            for phase in PHASES:
                a, b = timing[phase], counts[phase]
                check(all(a[f] == b[f] for f in TRACE), (n, seed, a, b))
                key = dict(n=n, seed=seed, phase=phase)
                ms, calls = float(a["ms"]), int(a["evaluations"])
                runs.append(dict(key, ms=ms, instrumented_ms=float(b["ms"]),
                                 process_peak=int(a["process_peak"]),
                                 evaluations_s=round(1000*calls/ms, 2) if calls else "",
                                 ms_generation=round(ms/3, 6) if calls else ""))
                counters.append(dict(key, **{f: int(b[f]) for f in COUNTS}))
                traces.append(dict(key, **{f: a[f] for f in TRACE[1:]}))
        for phase in PHASES[:-1]:
            times = [r["ms"] for r in runs if r["n"] == n and r["phase"] == phase]
            median = medians[n, phase] = statistics.median(times)
            prev = medians.get((n/2, phase))
            ratio = round(median/prev, 3) if prev else ""
            summary.append(dict(n=n, phase=phase, min_ms=min(times), median_ms=median,
                                max_ms=max(times), doubling=ratio))
            report.append(f"| {n} | {phase} | {median:.5f} | {ratio} |")
    for key, rows in (("runs", runs), ("trace", traces), ("counters", counters), ("summary", summary)):
        write(out / (key + ".csv"), rows)
    manifest = dict(schema="gaul-core-k3-v1", platform=platform.platform(), cpu=args.cpu,
                    revision=args.revision, threads=1, rng="builtin", objective="OneMax64",
                    crossover=0.9, mutation=0.1, elitism="parents_die", warmup=False,
                    compiler=compiler, seeds=SEEDS, sizes=sorted(set(args.sizes)),
                    generations=3, faults=["create", "grow-id", "grow-rank", "merge-fallback"],
                    worker_sha256={"clean": sha(clean), "counts": sha(probe)})
    (out / "manifest.json").write_bytes((json.dumps(manifest, indent=2) + "\n").encode())
    (out / "report.md").write_bytes(("\n".join(report) + "\n").encode())
    sums = "".join(f"{sha(p)}  {p.name}\n" for p in sorted(out.iterdir()))
    (out / "SHA256SUMS").write_bytes(sums.encode("ascii"))


if __name__ == "__main__":
    main()
