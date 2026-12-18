"""Aggregate serial time measurements without treating repeats as new seeds."""
import argparse
from itertools import product
from pathlib import Path
from statistics import median

from bounded_report import paired
from pilot import read, table
from timed import CASES, LIMITS, MODES, SEEDS, TASKS


def summarize(folder):
    timing = read(folder / "timing.csv")
    quality = read(folder / "quality.csv")
    if len(timing) != 630 or len(quality) != 840:
        raise ValueError("incomplete timed study")
    costs, cells, effects = [], [], []
    for task in TASKS:
        fixed, selection, rss, calls = {}, {}, {}, {}
        for seed in SEEDS:
            group = [r for r in timing if r["task"] == task and int(r["seed"]) == seed]
            if len({r["initial_sha256"] for r in group}) != 1:
                raise ValueError("initial objective mismatch")
            for mode in MODES:
                hashes = {r["fixed_sha256"] for r in group if r["mode"] == mode}
                if len(hashes) != 1:
                    raise ValueError("fixed trajectory mismatch")
            for case in CASES:
                rows = [r for r in group if (r["mode"], r["algorithm"]) == case]
                if sorted(r["repeat"] for r in rows) != ["0", "1", "2"]:
                    raise ValueError((task, seed, case))
                for ms in LIMITS:
                    if not all(float(r[f"elapsed_{ms}"]) <= ms/1000 < float(r[f"next_{ms}"])
                               for r in rows):
                        raise ValueError("invalid deadline")
                    calls[case, seed, ms] = median(int(r[f"calls_{ms}"]) for r in rows)
                for store, field in ((fixed, "fixed_s"), (selection, "selection_s"), (rss, "peak_bytes")):
                    store.setdefault(case, []).append(median(float(r[field]) for r in rows))
        for case in CASES:
            base = (case[0], "scan")
            row = dict(task=task, mode=case[0], algorithm=case[1],
                       fixed_s=median(fixed[case]), selection_s=median(selection[case]),
                       peak_bytes=median(rss[case]))
            for label, series in (("total", fixed), ("selection", selection)):
                ratios = [a/b for a, b in zip(series[base], series[case])]
                row[label+"_speedup"] = median(ratios)
                row[label+"_wins"] = sum(x > 1 for x in ratios)
            costs.append(row)
        for ms, kind in product(LIMITS, ("archive", "survivors")):
            values = {}
            for case in CASES:
                rows = sorted((r for r in quality if r["task"] == task and r["kind"] == kind and
                               int(r["ms"]) == ms and (r["mode"], r["algorithm"]) == case),
                              key=lambda r: int(r["seed"]))
                if [int(r["seed"]) for r in rows] != list(SEEDS) or any(
                        int(r["calls"]) != calls[case, int(r["seed"]), ms] for r in rows):
                    raise ValueError("mismatched quality samples")
                cell = dict(task=task, ms=ms, mode=case[0], algorithm=case[1], kind=kind,
                            all_five=sum(r["covered"] == "5" for r in rows) if task == "zdt3" else None)
                for metric in ("calls", "hv", "gd", "igd", "unique", "duplicate_fraction", "covered",
                               "spread", "spread_1", "spread_2", "spread_3", "spread_4", "spread_5"):
                    samples = [float(r[metric]) for r in rows if r[metric]]
                    cell[metric] = median(samples) if samples else None
                    values[case, metric] = samples
                cells.append(cell)
            pairs = [(("nsga2", "scan"), case) for case in CASES if case[0] != "nsga2"]
            pairs.extend(((m, "scan"), (m, "heap")) for m in MODES if m != "nsga2")
            for a, b in pairs:
                for metric in ("igd", "hv"):
                    x, y = values[a, metric], values[b, metric]
                    result = paired(y, x) if metric == "igd" else paired(x, y)
                    effects.append(dict(task=task, ms=ms, kind=kind, baseline="/".join(a),
                                        alternative="/".join(b), metric=metric, **result))
    table(folder / "costs.csv", costs)
    table(folder / "cells.csv", cells)
    table(folder / "effects.csv", effects)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path)
    summarize(parser.parse_args().folder)
