"""Paired archive and survivor comparisons on the independent ZDT seed block."""
import argparse
from itertools import product
import json
from pathlib import Path
from statistics import median

from bounded_report import paired, replay
from hybrid import BATCHES, FAMILIES, SEEDS, TASKS, name
from pilot import read, table

MODES = [name(f, n) for n, f in product(BATCHES, FAMILIES)]


def summarize(folder):
    runs = read(folder / "pilot.csv")
    serial = read(folder / "serial.csv")
    data = read(folder / "checkpoints.csv")
    expected = set(product(TASKS, MODES, SEEDS))
    if (len(runs) != len(serial) or len(runs) != len(expected) or
            {(r["task"], r["mode"], int(r["seed"])) for r in serial} != expected or
            {(r["objective"][:-3], r["mode"], int(r["seed"])) for r in runs} != expected):
        raise ValueError("unexpected run matrix")
    if any(r["status"] != "budget" or r["mutation_children"] != "9990" or
           r["crossover_children"] != "89910" for r in runs):
        raise ValueError("invalid run")
    cells, effects = [], []
    for task, calls, kind in product(TASKS, ("10000", "100000"), ("archive", "survivors")):
        values = {}
        for mode in MODES:
            rows = sorted((r for r in data if r["configuration"].startswith(task+"-") and
                           (r["mode"], r["calls"], r["kind"]) == (mode, calls, kind)),
                          key=lambda r: int(r["seed"]))
            if [int(r["seed"]) for r in rows] != list(SEEDS) or any(
                    r["survivor_calls"] != calls or r["size"] != "100" for r in rows):
                raise ValueError((task, mode, calls, kind))
            cost = [r for r in serial if r["task"] == task and r["mode"] == mode and calls == "100000"]
            cell = dict(task=task, calls=calls, kind=kind, mode=mode,
                        all_five=sum(r["covered"] == "5" for r in rows) if task == "zdt3" else None,
                        seconds=median(float(r["seconds"]) for r in cost) if cost else None,
                        peak_bytes=median(int(r["peak_bytes"]) for r in cost) if cost else None)
            for metric in ("hv", "gd", "igd", "unique", "duplicate_fraction", "covered",
                           "spread", "spread_1", "spread_2", "spread_3", "spread_4", "spread_5"):
                samples = [float(r[metric]) for r in rows if r[metric]]
                cell[metric] = median(samples) if samples else None
                values[mode, metric] = samples
            cells.append(cell)
        pairs = [(name(f, 100), name(f, 180)) for f in FAMILIES]
        for n in BATCHES:
            for a, b in (("maximin", "hybrid"), ("nsga2", "hybrid"),
                         ("nsga2", "hybrid_rank"), ("hybrid", "hybrid_rank"),
                         ("maximin", "hybrid_rank")):
                pairs.append((name(a, n), name(b, n)))
        for a, b in pairs:
            for metric in ("igd", "hv"):
                x, y = values[a, metric], values[b, metric]
                result = paired(y, x) if metric == "igd" else paired(x, y)
                effects.append(dict(task=task, calls=calls, kind=kind, baseline=a,
                                    alternative=b, metric=metric, **result))
    table(folder / "cells.csv", cells)
    table(folder / "effects.csv", effects)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path)
    parser.add_argument("--time-worker", type=Path)
    args = parser.parse_args()
    if args.time_worker:
        replay(args.folder, json.loads((args.folder / "pilot.json").read_bytes()),
               args.time_worker, SEEDS, MODES)
    summarize(args.folder)
