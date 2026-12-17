"""Compare four permutation crossovers with both starts and two controls."""
import argparse
from concurrent.futures import ThreadPoolExecutor
import csv
import gzip
import os
from pathlib import Path
from statistics import median

from compare import LOCAL, METHODS, require, trial
from instances import cost, instances
from timed import measure

CROSS = METHODS + ("pmx", "pmx_greedy", "cx", "cx_greedy", "erx", "erx_greedy")


def run(args):
    if args.tsplib:
        from tsplib_cases import cases
        graphs, refs = cases(args.tsplib)
    else:
        with Path(__file__).with_name("optima.csv").open() as f:
            refs = list(csv.DictReader(f))
        graphs = list(instances())
        require(len(graphs) == len(refs) == 36, "missing graphs")
    cpus = args.cpus or [None]
    require(len(set(cpus)) == len(cpus), "duplicate CPU")
    if args.cpus:
        require(hasattr(os, "sched_setaffinity"), "--cpus requires Linux affinity support")
        require(set(cpus) <= os.sched_getaffinity(0), "unavailable CPU")
    methods = LOCAL if args.local or args.tsplib else CROSS
    seeds = 30 if args.out else 1

    def batch(worker, repeat):
        # Pin this Linux thread and its child processes. Rotate instance IDs
        # after each complete timed pass. Repeat -1 is the evaluation study.
        if cpus[worker] is not None:
            os.sched_setaffinity(0, {cpus[worker]})
        rows = []
        for (family, n, index, g), ref in zip(graphs, refs):
            if (index + repeat) % len(cpus) != worker:
                continue
            if not args.out and not args.tsplib and (index or n not in (10, 64) or family != "sparse"):
                continue
            optimum = int(ref["optimum"])
            require((family, n, index) == (ref["family"], int(ref["n"]), int(ref["instance"]))
                    and cost(g, list(map(int, ref["tour"].split()))) == optimum, "reference")
            meta = dict(family=family, n=n, instance=index, optimum=optimum)
            if repeat < 0:
                base, times = trial(args.exe, g, optimum, seeds, methods)
                samples = [times]
                for _ in range(2 if args.out else 1):
                    replay, times = trial(args.exe, g, optimum, seeds, methods)
                    require(base == replay, "unstable crossover replay")
                    samples.append(times)
                for k, row in base.items():
                    rows.append(dict(**meta, **row, elapsed_us=median(t[k] for t in samples)))
            else:
                for row in measure(args.exe, g, optimum, seeds, repeat, methods):
                    rows.append(dict(**meta, repeat=repeat, **row))
            print(repeat, family, n, index, "verified", flush=True)
        return rows

    if args.out:
        args.out.mkdir()
    phases = [("timed", range(3 if args.out else 1))]
    if not args.timed_only:
        phases.insert(0, ("fixed", [-1]))
    with ThreadPoolExecutor(len(cpus)) as pool:
        for name, rounds in phases:
            rows = []
            for repeat in rounds:
                jobs = [pool.submit(batch, i, repeat) for i in range(len(cpus))]
                for job in jobs:
                    rows.extend(job.result())
            if args.out:
                with gzip.open(args.out / (name + ".csv.gz"), "xt", newline="") as f:
                    writer = csv.DictWriter(f, fieldnames=list(rows[0]), lineterminator="\n")
                    writer.writeheader()
                    writer.writerows(rows)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("exe")
    parser.add_argument("--local", action="store_true", help="compare 2-opt hybrids and controls")
    parser.add_argument("--tsplib", type=Path, help="run the 2-opt comparison on TSPLIB files")
    parser.add_argument("--out", type=Path, help="new directory for the complete series")
    parser.add_argument("--timed-only", action="store_true", help="repeat only the timed series")
    parser.add_argument("--cpus", type=int, nargs="+", help="Linux CPU IDs for parallel batches")
    run(parser.parse_args())
