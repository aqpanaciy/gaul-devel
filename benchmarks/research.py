"""Run independent Research trials concurrently for quality analysis only."""
import argparse
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import time

from series import name, plan, schedule, trial, write_json


def execute(worker, out, jobs):
    grid = plan("research")
    out.mkdir(parents=True, exist_ok=False)
    write_json(out/"plan.json", grid)
    start = time.monotonic()
    info = dict(jobs=jobs, timing="Concurrent trials. Do not compare elapsed times.")
    write_json(out/"concurrency.json", info)

    def launch(key):
        folder = out/name(key)
        before = time.monotonic()
        result = trial(worker, key, grid["budget"], folder)
        elapsed = time.monotonic() - before
        if result.returncode not in (0, 1) or not (folder/"SHA256SUMS").is_file():
            raise RuntimeError(folder)
        return f"{folder.name},{elapsed:.17g},{result.returncode}\n"

    with (out/"elapsed.csv").open("x", encoding="ascii", newline="") as log:
        log.write("trial,seconds,exit\n")
        with ThreadPoolExecutor(max_workers=jobs) as pool:
            # map returns results in the original shuffled schedule order.
            for index, row in enumerate(pool.map(launch, schedule(grid)), 1):
                log.write(row)
                if index % len(grid["cells"]) == 0:
                    log.flush()
                    print(index, round(time.monotonic()-start, 1), flush=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("worker", type=Path)
    parser.add_argument("out", type=Path)
    parser.add_argument("--jobs", required=True, type=int)
    args = parser.parse_args()
    if args.jobs < 1:
        parser.error("--jobs must be positive")
    execute(args.worker.resolve(strict=True), args.out, args.jobs)
