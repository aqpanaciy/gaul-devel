"""Check deterministic K1 and K3-K5 data alongside a K6 proof."""
import argparse
from itertools import groupby
import os
from pathlib import Path
import runpy

from detect import DATA, HERE, counters, executable, require, table, worker


def evolution(folder, host):
    trial = runpy.run_path(str(HERE.parent/"run.py"))["trial"]
    reference = DATA/"k1"/host
    for mode, file in (("counts", "counters.csv"), ("trace", "trace.csv")):
        rows = table(reference/file)
        for label, group in groupby(rows, key=lambda r: r["id"]):
            n, g, seed, kind = label.split("-")
            require(kind == mode, label)
            result = trial(executable(folder/mode, "evolution"), int(n), int(g), int(seed), mode, 60)
            require(result["status"] == "ok", label)
            if mode == "trace":
                require(result["trace"] == [list(r.values())[1:] for r in group], label)
            else:
                for row in group:
                    require(all(row[k] == result[k] for k in row), label)
        print(f"K1: {len(rows)} {mode} rows passed", flush=True)


def replay(build, host):
    os.environ.pop("K6_FAULT", None)
    memory = runpy.run_path(str(HERE.parent/"memory/run.py"))
    memory["faults"](executable(build/"ON", "entities"))
    reference = DATA/"k3"/host
    expected = table(reference/"counters.csv")
    states = {(r["n"], r["seed"], r["phase"]): r for r in table(reference/"trace.csv")}
    for (n, seed), rows in groupby(expected, key=lambda r: (r["n"], r["seed"])):
        actual = counters(build, seed, n, "")
        for row in rows:
            phase = row["phase"]
            result = actual.pop(phase)
            row.update(states.pop((n, seed, phase)))
            for field in row.keys() - {"n", "seed"}:
                require(row[field] == result[field], (n, seed, phase, field))
        require(not actual, (n, seed, "unexpected phases"))
    require(not states, "missing K3 states")
    print(f"K3: {len(expected)} counter rows and four allocation cases passed", flush=True)

    cases = runpy.run_path(str(HERE.parent/"fitness/run.py"))["CASES"]
    runs = table(DATA/"k4"/host/"runs.csv")
    for row in runs:
        args = [row["n"], row["seed"], cases.index(row["case"]), row["sin"]]
        lines = worker(build, "OFF", "fitness", args)
        require(len(lines) == 1 and lines[0].split(",")[2:4] == [row["calls"], row["final"]],
                (args, lines))
    print(f"K4: {len(runs)} evaluation counts and final states passed")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("build", type=Path)
    parser.add_argument("--k1", type=Path, required=True)
    parser.add_argument("--k5", type=Path, required=True)
    parser.add_argument("--host", choices=("gcc", "msvc"), required=True)
    args = parser.parse_args()
    evolution(args.k1, args.host)
    for name in ("runs.csv", "trace.csv", "negative.csv"):
        require((args.k5/name).read_bytes() == (DATA/"k5"/args.host/name).read_bytes(), name)
    print("K5: event hashes, checkpoints and negative controls passed", flush=True)
    replay(args.build, args.host)
