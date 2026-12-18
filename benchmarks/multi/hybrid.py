"""Independent fixed-mutation comparison of NSGA-II and Maximin hybrids."""
import argparse
from concurrent.futures import ThreadPoolExecutor
from functools import partial
import hashlib
from itertools import product
import json
from pathlib import Path

from pilot import trial, table

SEEDS = range(185600, 185610)
TASKS = ("zdt1", "zdt2", "zdt3")
FAMILIES = ("maximin", "nsga2", "hybrid", "hybrid_rank")
BATCHES = (100, 180)


def name(family, batch):
    return "nsga2" if (family, batch) == ("nsga2", 100) else f"{family}_{batch}"


def run(args):
    args.out.mkdir(parents=True, exist_ok=False)
    grid = [(task, seed, 100000, name(family, batch))
            for task, seed, batch, family in product(TASKS, SEEDS, BATCHES, FAMILIES)]
    plan = dict(grid=grid, seeds_sha256=hashlib.sha256(
        "".join(f"{seed}\n" for seed in SEEDS).encode()).hexdigest(),
        jobs=args.jobs, mutation_fraction=0.1, survivors=100)
    (args.out / "grid.json").write_bytes(json.dumps(plan, indent=2).encode())
    initial, runs, checkpoints = {}, [], []
    with ThreadPoolExecutor(args.jobs) as pool:
        for row, metrics, out in pool.map(partial(trial, options=args), grid):
            config = json.loads((out / "manifest.json").read_bytes())
            seed = row["seed"]
            batch = config["configuration"]["offspring"]
            if initial.setdefault(seed, row["initial"]) != row["initial"]:
                raise ValueError(f"unpaired trial {out}")
            if (row["status"] != "budget" or row["calls"] != "100000" or
                    row["mutation_children"] != "9990" or row["crossover_children"] != "89910" or
                    row["max_population"] != 100 or int(row["peak_size"]) != 100+batch):
                raise ValueError(f"operator or resource mismatch {out}")
            for m in metrics:
                if m["calls"] in ("10000", "100000"):
                    if (m["calls"] != m["survivor_calls"] or m["size"] != "100" or
                            int(m["generation"])*batch+100 != int(m["calls"])):
                        raise ValueError(f"partial checkpoint {out}")
            runs.append(row)
            checkpoints.extend(metrics)
    table(args.out / "pilot.csv", runs)
    table(args.out / "checkpoints.csv", checkpoints)
    for k in ("seed", "seed_sha256", "configuration", "configuration_sha256", "worker", "command"):
        del config[k]
    config.update(plan, pilot_sha256=hashlib.sha256(Path(__file__).read_bytes()).hexdigest())
    (args.out / "pilot.json").write_bytes((json.dumps(config, indent=2) + "\n").encode())


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("worker", type=Path)
    parser.add_argument("out", type=Path)
    parser.add_argument("--jobs", type=int, default=1)
    run(parser.parse_args())
