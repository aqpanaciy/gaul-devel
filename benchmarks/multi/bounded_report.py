"""Verify the bounded pilot against 6.5 and compare matched ZDT checkpoints."""
import argparse
import hashlib
from itertools import product
import json
import os
from pathlib import Path
import random
from statistics import median
import subprocess
import tempfile
import time

from pilot import read, table

BASE = Path(__file__).resolve().parents[2] / "docs/benchmark/0.1853/zdt"
TASKS = ("zdt1", "zdt2", "zdt3")
MODES = ("best_set", "pareto_set", "maximin", "fronts", "nsga2_190", "nsga2")


def replay(folder, manifest, worker, seeds=range(185200, 185210),
           modes=tuple(m for m in MODES if m != "pareto_set")):
    """Time one worker at a time in balanced order, including its event writes."""
    if hashlib.sha256(worker.read_bytes()).hexdigest() != manifest["worker_sha256"]:
        raise ValueError("use the original worker")
    rows = []
    for task, seed in product(TASKS, seeds):
        shift = seed % len(modes)
        for mode in modes[shift:] + modes[:shift]:
            command = [str(worker), "30", "100000", str(seed), "builtin", "fixed", task, mode]
            with tempfile.TemporaryFile() as output:
                start = time.perf_counter()
                subprocess.run(command, check=True, stdout=output,
                               env=dict(os.environ, OMP_NUM_THREADS="1", OMP_THREAD_LIMIT="1"))
                seconds = time.perf_counter() - start
                output.seek(-128, 2)
                end = output.read().splitlines()[-1].split()
                if end[:2] != [b"end", b"100000"] or end[-1] != b"budget":
                    raise ValueError(command)
            rows.append(dict(task=task, seed=seed, mode=mode, seconds=seconds, peak_bytes=int(end[4])))
    table(folder / "serial.csv", rows)


def paired(a, b):
    # Positive means higher HV or lower IGD for b.
    rng = random.Random(185301)
    delta = [y-x for x, y in zip(a, b)]
    samples = sorted(median(rng.choices(delta, k=len(delta))) for _ in range(10000))
    return dict(wins=sum(x > 0 for x in delta), ties=delta.count(0),
                median_gain=median(delta), low=samples[249], high=samples[9749])


def summarize(folder):
    old = [r for r in read(BASE / "checkpoints.csv") if r["valid"] == "1"]
    data = read(folder / "checkpoints.csv")
    if len(old) != 780 or [r for r in data if r["mode"] in MODES[:2]] != old:
        raise ValueError("changed 6.5 control checkpoints")
    times = read(folder / "serial.csv")
    cells, effects = [], []
    for task, calls, kind in product(TASKS, ("10000", "100000"), ("archive", "survivors")):
        values = {}
        for mode in MODES:
            if calls == "100000" and mode == "pareto_set":
                continue
            budget = calls if mode in MODES[:2] else "100000"
            rows = [r for r in data if r["configuration"].startswith(task+"-") and
                    (r["mode"], r["calls"], r["budget"], r["kind"]) == (mode, calls, budget, kind)]
            if [int(r["seed"]) for r in rows] != list(range(185200, 185210)):
                raise ValueError((task, mode, calls, kind))
            cost = [r for r in times if r["task"] == task and r["mode"] == mode and calls == "100000"]
            if calls == "100000" and len(cost) != 10:
                raise ValueError("missing serial measurements")
            cell = dict(task=task, calls=calls, kind=kind, mode=mode,
                        all_five=sum(r["covered"] == "5" for r in rows) if task == "zdt3" else None,
                        seconds=median(float(r["seconds"]) for r in cost) if cost else None,
                        peak_bytes=median(int(r["peak_bytes"]) for r in cost) if cost else None)
            for name in ("hv", "gd", "igd", "spread", "covered", "size", "unique",
                         "duplicate_fraction", "spread_1", "spread_2", "spread_3", "spread_4", "spread_5"):
                samples = [float(r[name]) for r in rows if r[name]]
                cell[name] = median(samples) if samples else None
                values[mode, name] = samples
            cells.append(cell)
        comparisons = list(zip(MODES[2:], MODES[3:]))
        comparisons.append(("maximin", "nsga2"))
        for a, b in comparisons:
            for metric in ("hv", "igd"):
                x, y = values[a, metric], values[b, metric]
                result = paired(x, y) if metric == "hv" else paired(y, x)
                effects.append(dict(task=task, calls=calls, kind=kind, baseline=a,
                                    alternative=b, metric=metric, **result))
    table(folder / "cells.csv", cells)
    table(folder / "effects.csv", effects)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path)
    parser.add_argument("--time-worker", type=Path, help="run serial timing before analysis")
    args = parser.parse_args()
    if args.time_worker:
        replay(args.folder, json.loads((args.folder / "pilot.json").read_bytes()), args.time_worker)
    summarize(args.folder)
