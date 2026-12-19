"""Verify K3 handoffs and compare semantic checkpoints across toolchains."""
import csv
import json
import statistics
import sys
from pathlib import Path

from run import PHASES, check, sha


def verify(directory):
    d = Path(directory)
    expected = {"manifest.json", "report.md", "runs.csv", "counters.csv", "summary.csv", "trace.csv"}
    for line in (d / "SHA256SUMS").read_text().splitlines():
        digest, name = line.split()
        check(name in expected and digest == sha(d / name), name)
        expected.remove(name)
    check(not expected, expected)
    meta = json.loads((d / "manifest.json").read_text())
    check(meta["schema"] == "gaul-core-k3-v1", meta["schema"])
    keys = {(n, s, p) for n in meta["sizes"] for s in meta["seeds"] for p in PHASES}
    data = {}
    for table in ("runs", "trace", "counters"):
        with (d / (table + ".csv")).open(newline="") as stream:
            rows = list(csv.DictReader(stream))
        data[table] = {(int(r["n"]), int(r["seed"]), r["phase"]): r for r in rows}
        check(len(rows) == len(keys) and data[table].keys() == keys, table)
    with (d / "summary.csv").open(newline="") as stream:
        todo = {(n, p) for n in meta["sizes"] for p in PHASES[:-1]}
        for r in csv.DictReader(stream):
            n, p = int(r["n"]), r["phase"]
            todo.remove((n, p))
            times = [float(data["runs"][n, s, p]["ms"]) for s in meta["seeds"]]
            check(statistics.median(times) == float(r["median_ms"]), (n, p))
        check(not todo, todo)
    print(d, len(keys), "checkpoints OK")
    return {k: tuple(r[f] for f in ("size", "capacity", "deaths", "evaluations", "digest"))
            for k, r in data["trace"].items()}


if __name__ == "__main__":
    baseline = verify(sys.argv[1])
    for path in sys.argv[2:]:
        check(verify(path) == baseline, f"semantic mismatch in {path}")
