"""Run one sequential K1 series in fresh processes. No quality stopping."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import platform
import subprocess
import sys
import time

MODES = ("clean", "phases", "counts", "trace")
SEEDS = (12345678, 12450407, 12555136)
SIZES = (100, 1000, 5000, 10000, 20000, 50000, 100000)
PHASES = "create extinction fill initial_score initial_rank crossover mutation offspring survival".split()
FIELDS = "done size best genome calls peak_bytes total".split() + PHASES + "lookups slots shifts removed".split()


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def schedule(args):
    if args.size:
        yield args.size, args.generations, args.seed, args.mode
        return
    sizes = SIZES[:2] if args.quick else SIZES
    for n in sizes:
        if n >= 50000:
            yield n, 3, SEEDS[0], "clean"
            yield n, 3, SEEDS[0], "phases"
            continue
        for i, seed in enumerate(SEEDS):
            for mode in (("phases", "clean") if i % 2 else ("clean", "phases")):
                yield n, 3, seed, mode
        if n <= 10000:
            for mode in ("counts", "trace"):
                yield n, 3, SEEDS[0], mode
    if not args.quick:
        for n in (1000, 10000):
            for mode in ("clean", "phases"):
                yield n, 30, SEEDS[0], mode


def trial(exe, n, g, seed, mode, limit):
    cmd = [str(exe), str(n), str(g), str(seed)]
    row = dict(n=n, generations=g, seed=seed, mode=mode, status="ok",
               id=f"{n}-{g}-{seed}-{mode}", command=cmd)
    start = time.monotonic()
    try:
        job = subprocess.run(cmd, capture_output=True, text=True, timeout=limit if n >= 50000 else None)
    except subprocess.TimeoutExpired:
        return dict(row, status="timeout", elapsed=time.monotonic()-start)
    if job.returncode:
        return dict(row, status="limit_unavailable" if job.returncode == 3 else "worker_error",
                    exit=job.returncode, error=job.stderr[-500:])
    trace = []
    for line in job.stdout.splitlines():
        tag, *values = line.split(",")
        if tag == "trace":
            trace.append(values)
        elif tag == "run" and len(values) == len(FIELDS):
            row.update(zip(FIELDS, values))
        else:
            raise ValueError(line)
    if int(row["done"]) != g or int(row["size"]) != n:
        row["status"] = "extinction" if int(row["size"]) == 0 else "incomplete"
    row["trace"] = trace
    return row


def cpu():
    if os.name == "nt":
        import winreg
        with winreg.OpenKey(winreg.HKEY_LOCAL_MACHINE,
                            r"HARDWARE\DESCRIPTION\System\CentralProcessor\0") as key:
            return winreg.QueryValueEx(key, "ProcessorNameString")[0].strip()
    return next((s.split(":")[1].strip() for s in Path("/proc/cpuinfo").read_text().splitlines()
                 if s.startswith("model name")), platform.processor())


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("build", type=Path)
    p.add_argument("out", type=Path)
    p.add_argument("--revision", required=True)
    choice = p.add_mutually_exclusive_group()
    choice.add_argument("--quick", action="store_true")
    choice.add_argument("--size", type=int, choices=SIZES)
    p.add_argument("--generations", type=int, choices=(3, 30), default=3)
    p.add_argument("--mode", choices=MODES, default="clean")
    p.add_argument("--seed", type=int, default=SEEDS[0])
    p.add_argument("--limit", type=int, default=60)
    args = p.parse_args()
    if args.limit < 1 or not 0 <= args.seed < 2**32:
        p.error("invalid time limit or seed")
    args.out.mkdir(parents=True, exist_ok=False)
    matrix = list(schedule(args))
    builds = {}
    for mode in sorted({m for _, _, _, m in matrix}):
        base = args.build.resolve()/mode
        exe = base/("evolution.exe" if os.name == "nt" else "evolution")
        lib = base/("gaul.dll" if os.name == "nt" else "library/libgaul.so")
        builds[mode] = dict(exe=str(exe), worker=digest(exe), library=digest(lib),
                            compiler=(base/"compiler.txt").read_text().strip())
        if trial(exe, 100, 3, SEEDS[0], mode, args.limit)["status"] != "ok":
            raise RuntimeError(f"warmup failed for {mode}")
    manifest = dict(schema="gaul-core-k1-v1", revision=args.revision, builds=builds,
                    platform=platform.platform(), cpu=cpu(), threads=1, python=platform.python_version(),
                    problem="OneMax 64", selection="bestof2", crossover=["doublepoints", .9],
                    mutation=["singlepoint", .1], policy="PARENTS_DIE", generator="builtin",
                    warmup="one process per mode, N=100, G=3, seed 12345678",
                    stop="generations", large_seconds=args.limit, large_bytes=2**30,
                    matrix=matrix, command=sys.argv)
    (args.out/"manifest.json").write_text(json.dumps(manifest, indent=2)+"\n", encoding="utf8")
    blocked = set()
    with (args.out/"raw.jsonl").open("x", encoding="utf8", newline="\n") as log:
        for n, g, seed, mode in matrix:
            if n in blocked:
                row = dict(id=f"{n}-{g}-{seed}-{mode}", n=n, generations=g, seed=seed,
                           mode=mode, status="skipped_after_timeout")
            else:
                row = trial(builds[mode]["exe"], n, g, seed, mode, args.limit)
            if row["status"] == "timeout":
                blocked.add(n)
            print(row["id"], row["status"], row.get("total", ""), flush=True)
            print(json.dumps(row), file=log, flush=True)


if __name__ == "__main__":
    main()
