"""Compute matched-work and matched-generation ZDT metrics outside timing."""
import argparse
from concurrent.futures import ProcessPoolExecutor
from functools import lru_cache
import gzip
import json
from pathlib import Path
import struct
import sys

from indicators import reference, quality, front
from pilot import read, table
from scaling import BUDGET, digest

cached = lru_cache(maxsize=3)(reference)


def reduce_run(item):
    folder, row = item
    task, seed, mode, size = row["task"], row["seed"], row["mode"], int(row["size"])
    sha, parts = cached(task)
    stem = f"{task}-{seed}-{size}-{mode}"
    raw = (folder/(stem+".bin")).read_bytes()
    if len(raw) != BUDGET*32 or digest(raw) != row["trajectory_sha256"]:
        raise ValueError(stem)
    results = []
    with gzip.open(folder/(stem+"-front.csv.gz"), "wt", encoding="ascii", newline="") as out:
        out.write("calls,kind,id,f1,f2,multiplicity\n")
        for calls in sorted({size*100, BUDGET}):
            end = 32*calls
            block = size*16
            archive = front(pair for i in range(0, end, block*2)
                            for pair in struct.iter_unpack("=dd", raw[i:i+block]))
            survivors = front(struct.iter_unpack("=dd", raw[end-block:end]))
            for kind, points in (("archive", archive), ("survivors", survivors)):
                for i, ((x, y), copies) in enumerate(points.items()):
                    out.write(f"{calls},{kind},{i},{x:.17g},{y:.17g},{copies}\n")
                metrics = quality(points, parts)
                for i in range(1, 6):
                    metrics.setdefault(f"spread_{i}", None)
                total = sum(points.values())
                results.append(dict(task=task, seed=seed, mode=mode, size=size, kind=kind,
                                    calls=calls, generation=calls//size-1, unique=len(points),
                                    nondominated=total, duplicate_fraction=(total-len(points))/total,
                                    reference_sha256=sha, **metrics))
    return results


def analyze(folder, jobs):
    if json.loads((folder/"manifest.json").read_bytes())["byteorder"] != sys.byteorder:
        raise ValueError("incompatible raw trace byte order")
    work = [(folder, row) for row in read(folder/"timing.csv")
            if row["algorithm"] == "scan" and row["cost"] == "0"]
    if len(work) != 288:
        raise ValueError("incomplete trial series")
    with ProcessPoolExecutor(jobs) as pool:
        rows = [r for group in pool.map(reduce_run, work) for r in group]
    table(folder/"quality.csv", rows)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path)
    parser.add_argument("--jobs", type=int, default=1)
    args = parser.parse_args()
    analyze(args.folder, args.jobs)
