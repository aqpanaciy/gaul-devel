"""Audit fixed-budget results without treating runner speed as a correctness test."""
import argparse
from collections import defaultdict
import math
from pathlib import Path

from compact import TASKS, inventory, load, require, rows
from report import BINARY, paired
from run import MATRIX, file_hash, write_json
from series import name, plan, schedule, trial

CONTROL = "0adcf1db1afe3be628cce4b05f8f687818320d26"
# Absolute and relative error for the same binary64 input, never a search trajectory.
TOLERANCE = {"sphere": (1e-320, 8e-15), "rosenbrock": (1e-13, 5e-13),
             "rastrigin": (1e-12, 1e-14), "ackley": (5e-14, 1e-14)}
FRONTS = ("archive_igd", "survivors_igd", "archive_hv", "survivors_hv")


def evaluate(task, x):
    if task == "rosenbrock":
        return math.fsum(100*(b-a*a)**2 + (1-a)**2 for a, b in zip(x, x[1:]))
    squared = math.fsum(a*a for a in x)
    if task == "sphere":
        return squared
    waves = math.fsum(math.cos(math.tau*a) for a in x)
    if task == "rastrigin":
        return 10*len(x) + squared - 10*waves
    return 20 + math.e - 20*math.exp(-.2*math.sqrt(squared/len(x))) - math.exp(waves/len(x))


def audit_real(path, task, n):
    lo, hi = TASKS[task]["bounds"]
    absolute, relative = TOLERANCE[task]
    count, largest = 0, 0.
    previous = None
    for event in rows(path, ("genome", "best", "calls", "event")):
        if not event["best"]:
            continue
        pair = event["genome"], event["best"]
        if pair == previous:
            continue
        x = list(map(float, event["genome"].split()))
        require(len(x) == n and all(lo <= a <= hi for a in x), f"invalid coordinates in {path}")
        score = evaluate(task, x)
        error = abs(float(event["best"])-score)
        limit = absolute + relative*abs(score)
        require(error <= limit, f"{path} call {event['calls']}: error {error} exceeds {limit}")
        count += 1
        largest = max(largest, error/limit)
        previous = pair
    require(count, f"no incumbents in {path}")
    return count, largest


def references(grid):
    path = MATRIX.parent/"portable"/(grid["profile"]+".csv")
    fields = ("trial", "configuration", "status", "calls", "best", "first_hit", "error",
              "trace_sha256", "initial", *FRONTS)
    records = list(rows(path, fields))
    by_name = {r["trial"]: r for r in records}
    require(len(records) == len(by_name) and set(by_name) == {name(k) for k in schedule(grid)},
            f"missing or duplicate controls in {path}")
    return by_name


def exact(folder, row, ref):
    for k in ("configuration", "calls", "best", "first_hit", "error", "status"):
        require(row[k] == ref[k], f"{folder.name}: mismatch in {k}")
    require(file_hash(folder/"trace.csv") == ref["trace_sha256"], f"{folder.name}: trace mismatch")


def replay_binary(worker, out):
    """Replay only the inexpensive integer controls on a second platform."""
    out.mkdir(parents=True, exist_ok=False)
    identities = {}
    for profile in ("smoke", "regression"):
        grid = plan(profile)
        controls = references(grid)
        for key in schedule(grid):
            if key[0] not in BINARY:
                continue
            folder = out/name(key)
            trial(worker, key, grid["budget"], folder).check_returncode()
            result, = rows(folder/"runs.csv", ("status",))
            exact(folder, result, controls[folder.name])
            identities[folder.name] = controls[folder.name]["trace_sha256"]
    write_json(out/"verified.json", dict(control=CONTROL, traces=identities))
    print(len(identities), "exact binary traces")


def check_status(row, key, profile):
    if row["status"] == "budget":
        return
    # A pair needs two slots. Selection rejects it even at 9999 live entities.
    require(profile in ("regression", "research") and key[2] == "pareto_set"
            and row["status"] == "resource" and int(row["peak_size"]) in (9999, 10000)
            and 0 < int(row["calls"]) == int(row["survivor_calls"]) < int(row["budget"])
            and 0 < int(row["peak_bytes"]) < 2**30 and row["worker_exit"] == "0",
            f"unexpected stop in {name(key)}: {row['status']}")


def audit(raw, meta, data):
    grid = meta["plan"]
    profile = grid["profile"]
    controls = references(grid) if profile in ("smoke", "regression") else {}
    binary = {}
    checks = defaultdict(int)
    maxima = defaultdict(float)
    effects = defaultdict(list)
    excluded = []
    for r in data:
        task = r["task"]
        key = task, int(r["instance"]), r["method"], int(r["seed"])
        folder = raw/name(key)
        sums = folder/"SHA256SUMS"
        require(file_hash(sums) == r["inventory"] and sums.read_text() == inventory(folder),
                f"wrong or modified source {folder}")
        check_status(r, key, profile)
        if r["status"] != "budget":
            excluded.append(folder.name)
        ref = controls.get(folder.name)
        if ref:
            require(ref["configuration"] == r["configuration"], f"configuration drift in {folder}")
        if task in BINARY:
            if ref:
                exact(folder, r, ref)
                binary[folder.name] = ref["trace_sha256"]
            continue
        if task in TOLERANCE:
            count, ratio = audit_real(folder/"trace.csv", task, key[1])
            checks[task] += count
            maxima[task] = max(maxima[task], ratio)
        if ref and ref["status"] == r["status"] == "budget":
            # Never pair by seed alone. Divergent initial conditions are an error.
            require(r["initial"] == ref["initial"], f"initial population changed in {folder}")
            for metric in (FRONTS if task.startswith("zdt") else ("error",)):
                delta = float(ref[metric])-float(r[metric])
                effects[name(key[:3])+"/"+metric].append(-delta if metric.endswith("_hv") else delta)
    return dict(control=CONTROL if controls else None, profile=profile, trials=len(data),
                environment=meta["environment"], exact_traces=binary, resource_stops=excluded,
                checked_scores=checks, max_fraction_of_tolerance=maxima,
                paired_gains={k: paired(v) for k, v in effects.items()})


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    sub = parser.add_subparsers(dest="action", required=True)
    check = sub.add_parser("check")
    check.add_argument("raw", type=Path)
    check.add_argument("compact", type=Path)
    check.add_argument("result", type=Path)
    replay = sub.add_parser("binary")
    replay.add_argument("worker", type=Path)
    replay.add_argument("out", type=Path)
    args = parser.parse_args()
    if args.action == "binary":
        replay_binary(args.worker, args.out)
    else:
        result = audit(args.raw, *load(args.compact))
        write_json(args.result, result)
        print(result["trials"], "trials,", len(result["exact_traces"]), "exact traces,",
              len(result["resource_stops"]), "resource stops")
