"""Reduce timed worker traces after all serial measurements have finished."""
import argparse
from concurrent.futures import ProcessPoolExecutor
from functools import lru_cache
import gzip
import json
from pathlib import Path
from statistics import median
import struct
import sys

from indicators import front, quality, reference
from pilot import read, table
from timed import CASES, FRAME, LIMITS, MODES, SEEDS, TASKS, digest

cached_reference = lru_cache(maxsize=3)(reference)


def reduce_trace(job):
    folder, task, seed, mode, timings = job
    sha, parts = cached_reference(task)
    stem = f"{task}-{seed}-{mode}"
    raw = (folder / (stem+".bin")).read_bytes()
    if (len(raw) < 1000*FRAME or len(raw) % FRAME or
            {r["fixed_sha256"] for r in timings} != {digest(raw[:1000*FRAME])}):
        raise ValueError(f"invalid replay {stem}")
    results = []
    with gzip.open(folder / (stem+"-front.csv.gz"), "wt", encoding="ascii", newline="") as out:
        out.write("algorithm,ms,calls,kind,id,f1,f2,multiplicity\n")
        for family, alg in CASES:
            if family != mode:
                continue
            rows = [r for r in timings if r["algorithm"] == alg]
            if sorted(r["repeat"] for r in rows) != ["0", "1", "2"]:
                raise ValueError(stem)
            for ms in LIMITS:
                calls = median(int(r[f"calls_{ms}"]) for r in rows)
                end = calls//100 * FRAME
                if not 0 < end <= len(raw) or calls % 100:
                    raise ValueError("invalid generation boundary")
                archive = front(pair for i in range(0, end, FRAME)
                                for pair in struct.iter_unpack("=dd", raw[i:i+FRAME//2]))
                survivors = front(struct.iter_unpack("=dd", raw[end-FRAME//2:end]))
                for kind, points in (("archive", archive), ("survivors", survivors)):
                    total = sum(points.values())
                    for i, ((x, y), copies) in enumerate(points.items()):
                        out.write(f"{alg},{ms},{calls},{kind},{i},{x:.17g},{y:.17g},{copies}\n")
                    metrics = quality(points, parts)
                    for i in range(1, 6):
                        metrics.setdefault(f"spread_{i}", None)
                    results.append(dict(task=task, seed=seed, mode=mode, algorithm=alg, ms=ms,
                                        calls=calls, kind=kind, unique=len(points), nondominated=total,
                                        duplicate_fraction=(total-len(points))/total,
                                        reference_sha256=sha, **metrics))
    return results


def analyze(folder, jobs):
    manifest = json.loads((folder/"manifest.json").read_bytes())
    if manifest["byteorder"] != sys.byteorder:
        raise ValueError("incompatible raw trace byte order")
    timings = read(folder/"timing.csv")
    work = []
    for task in TASKS:
        for seed in SEEDS:
            for mode in MODES:
                subset = [r for r in timings if (r["task"], int(r["seed"]), r["mode"]) == (task, seed, mode)]
                work.append((folder, task, seed, mode, subset))
    with ProcessPoolExecutor(jobs) as pool:
        rows = [r for group in pool.map(reduce_trace, work) for r in group]
    table(folder/"quality.csv", rows)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path)
    parser.add_argument("--jobs", type=int, default=1)
    args = parser.parse_args()
    analyze(args.folder, args.jobs)
