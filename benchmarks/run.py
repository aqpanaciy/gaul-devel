"""Run one sequential GAUL benchmark in a new directory."""
import argparse
import csv
import hashlib
import json
import math
import os
from pathlib import Path
import platform
import subprocess
import sys
import time

MATRIX = Path(__file__).resolve().parents[1] / "docs/benchmark/0.1853/matrix.json"
ZDT_MODES = ("best_set", "pareto_set", "maximin", "fronts", "nsga2_190", "nsga2",
             "nsga2_180", "maximin_100", "maximin_180", "hybrid_100", "hybrid_180",
             "hybrid_rank_100", "hybrid_rank_180")


def digest(data):
    return hashlib.sha256(data).hexdigest()


def file_hash(path):
    h = hashlib.sha256()
    with path.open("rb") as stream:
        for chunk in iter(lambda: stream.read(65536), b""):
            h.update(chunk)
    return h.hexdigest()


def uint(text):
    if not text.isascii() or not text.isdecimal() or int(text) > 0xffffffff:
        raise argparse.ArgumentTypeError("expected an unsigned 32-bit integer")
    return int(text)


def arguments():
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    parser.add_argument("--worker", type=Path, required=True)
    parser.add_argument("--task", required=True)
    parser.add_argument("--algorithm", required=True)
    parser.add_argument("--de-f", type=float, help="fixed DE weight in [0, 2] (default 0.8)")
    parser.add_argument("--de-cr", type=float, help="DE crossover probability in [0, 1] (default 0.9)")
    parser.add_argument("--dimension", type=uint, required=True)
    parser.add_argument("--budget", type=uint, default=100000)
    parser.add_argument("--seed", type=uint, required=True)
    parser.add_argument("--prng", choices=["builtin", "mt19937"], default="builtin")
    parser.add_argument("--stop", choices=["fixed", "target"], default="fixed")
    parser.add_argument("--crossover", choices=["doublepoints", "singlepoints"], default="doublepoints")
    parser.add_argument("--mutation", choices=["singlepoint", "multipoint"], default="singlepoint")
    parser.add_argument("--survival", choices=["parents_die", "one_parent_survives",
                                               *ZDT_MODES])
    parser.add_argument("--out", type=Path, required=True)
    args = parser.parse_args()
    matrix = json.loads(MATRIX.read_bytes())
    task = matrix["tasks"].get(args.task, {})
    args.real = task.get("group") == "real"
    args.zdt = task.get("group") == "zdt"
    if args.survival is None:
        args.survival = "best_set" if args.zdt else "parents_die"
    args.bounds = task.get("bounds")
    algorithms = ("ga", "de", "pso") if args.real else ("ga",)
    if args.zdt:
        algorithms = ("moga",)
        if args.survival not in ZDT_MODES or args.stop != "fixed":
            parser.error("ZDT requires set survival and fixed cost")
    elif args.survival in ZDT_MODES:
        parser.error("set survival requires ZDT")
    if (task.get("group") not in ("binary", "real", "zdt") or args.algorithm not in algorithms or
            args.prng not in (matrix["default_rng"], task.get("optional_rng"))):
        parser.error(f"unsupported combination: {args.task}/{args.algorithm}/{args.prng}")
    if args.algorithm != "de" and (args.de_f is not None or args.de_cr is not None):
        parser.error("--de-f and --de-cr require DE")
    args.de_f = 0.8 if args.de_f is None else args.de_f
    args.de_cr = 0.9 if args.de_cr is None else args.de_cr
    if not (0 <= args.de_f <= 2 and 0 <= args.de_cr <= 1):
        parser.error("expected finite DE parameters with 0 <= F <= 2 and 0 <= CR <= 1")
    if args.dimension not in task["sizes"]:
        parser.error(f"unsupported {args.task} dimension")
    if args.task != "trap5" and ((args.crossover, args.mutation) != (
            "doublepoints", "singlepoint") or (not args.zdt and args.survival != "parents_die")):
        parser.error("alternative operators require trap5")
    return args


def write_json(path, value):
    path.write_bytes((json.dumps(value, indent=2, sort_keys=True) + "\n").encode())


def write_row(path, row):
    with path.open("w", newline="", encoding="utf-8") as f:
        writer = csv.DictWriter(f, fieldnames=row, lineterminator="\n")
        writer.writeheader()
        writer.writerow(row)


def collect(args, key, elapsed, code):
    """Stream events to disk, retaining the incumbent even on worker failure."""
    out = args.out
    calls = hit = 0
    best = genome = generation = peak = rss = size = diversity = None
    loose = medium = repairs = None
    status = "worker"
    streams = []
    with (out / "events.tmp").open(encoding="ascii") as events, (
            out / "trace.csv").open("w", newline="", encoding="utf-8") as trace:
        writer = csv.writer(trace, lineterminator="\n")
        writer.writerow([*key, "event", "calls", "generation", "best", "genome",
                         "population_sha256", "stream_sha256"])
        for line in events:
            fields = line.split()
            if not fields:
                continue
            if fields[0] == "stream":
                calls = int(fields[1])
                streams.append(digest(bytes.fromhex(fields[2])))
                writer.writerow([*key.values(), "stream_start" if len(streams) == 1
                                 else "stream_end", calls, generation, best, genome,
                                 None, streams[-1]])
            elif fields[0] == "event":
                _, event, count, batch, value, genome = fields
                calls = int(count)
                best = float(value) if args.real else int(value)
                genome = genome.replace(",", " ")
                if event == "generation":
                    generation = int(batch)
                writer.writerow([*key.values(), event, calls, generation, best, genome,
                                 None, None])
            elif fields[0] == "population":
                calls = int(fields[2])
                members = fields[3:]
                size = len(members)
                diversity = None
                if args.real and size > 1:
                    width = args.bounds[1] - args.bounds[0]
                    axes = zip(*(map(float, member.split(",")) for member in members))
                    # Pairwise squared distances from the centered sum of squares.
                    squared = 0.0
                    for axis in axes:
                        mean = math.fsum(axis) / size
                        squared += math.fsum(((x - mean) / width)**2 for x in axis)
                    diversity = math.sqrt(2 * squared / ((size - 1) * args.dimension))
                elif size > 1:
                    ones = [column.count("1") for column in zip(*members)]
                    diversity = (2 * sum(k * (size - k) for k in ones)
                                 / (size * (size - 1) * args.dimension))
                writer.writerow([*key.values(), fields[1], calls, generation, best, genome,
                                 digest(" ".join(members).encode()), None])
            elif fields[0] == "targets":
                loose, medium, repairs = map(int, fields[1:])
            elif fields[0] == "end":
                calls, hit, peak, rss = map(int, fields[1:5])
                status = fields[5]
            else:
                raise ValueError("unexpected worker output")
        if code or len(streams) != (0 if args.algorithm == "pso" else 2):
            status = "worker"
        if (calls > args.budget or hit > calls or
                (status == "budget" and calls != args.budget) or
                (status == "target" and (not hit or hit != calls or args.stop != "target"))):
            status = "invalid"
        writer.writerow([*key.values(), status, calls, generation, best, genome, None, None])
    valid = status in ("budget", "target")
    error = None if best is None else abs(best) if args.real else args.dimension - best
    extra = {}
    if args.real:
        extra = dict(hit_1e_2=loose or None, hit_1e_4=medium or None, hit_1e_6=hit or None,
                     repairs=repairs if args.algorithm != "pso" else None)
    write_row(out / "runs.csv", dict(key, objective=f"{args.task}-v1", budget=args.budget,
              calls=calls, gradients=0, status=status, first_hit=hit or None,
              best=best, error=error, seconds=elapsed, size=size, diversity=diversity,
              peak_size=peak, peak_bytes=rss, failure=None if valid else status, worker_exit=code, **extra))
    # A one-trial Wilson interval has one endpoint at zero or one.
    bound = 1 / (1 + 1.959964 ** 2)
    write_row(out / "summary.csv", dict(key, total=1, valid=int(valid), invalid=int(not valid),
              target=1e-6 if args.real else args.dimension, hits=int(valid and bool(hit)),
              rate=int(bool(hit)) if valid else None,
              low95=(bound if hit else 0) if valid else None,
              high95=(1 if hit else 1 - bound) if valid else None,
              ert=hit if valid and hit else None, calls_median=calls if valid else None,
              error_median=error if valid else None, seconds_median=elapsed if valid else None,
              diversity_median=diversity if valid else None))
    report = (f"# {key['configuration']}\n\nSeed {args.seed}, dimension {args.dimension}. "
              f"Stopped with {status} after {calls} of {args.budget} calls. "
              f"First hit {hit or 'unavailable'}. Worker elapsed time {elapsed:.6f} s.\n\n"
              "One trial. Compare matching instances and stopping policies only. "
              "Exclude failed trials. See manifest.json for the command and build.\n")
    (out / "report.md").write_bytes(report.encode())
    if valid:
        (out / "events.tmp").unlink()
    return valid


def main():
    args = arguments()
    out = args.out
    worker = args.worker.resolve(strict=True)
    revision, compiler, build, flags, library = Path(str(worker) + ".build").read_text(
        encoding="utf-8").splitlines()
    if args.real or args.zdt:
        settings = {
            "ga": dict(selection="bestof2", crossover=["blend", 0.5, 0.9],
                       mutation=["gaussian_one_axis", 0.1, 0.1], survival="parents_die"),
            "de": dict(strategy="rand/1/bin-v2", weight=args.de_f, crossover_probability=args.de_cr,
                       crossover_rule="one forced coordinate, independent draws on all others"),
            "pso": dict(profile="classic", inertia=0.7298, cognitive=1.49618,
                        social=1.49618, velocity_limit=0.2, restart="none"),
        }
        if args.zdt:
            from multi import indicators, collect as multi
            sha, parts = indicators.reference(args.task)
            settings["moga"] = dict(settings["ga"], survival=args.survival,
                                    ranking="negative_sum", reference_version=1, reference_sha256=sha)
            if args.survival not in ("best_set", "pareto_set"):
                batch = 100 if args.survival == "nsga2" or args.survival.endswith("_100") else (
                    180 if args.survival.endswith("_180") else 190)
                mutants = 18 if batch == 180 else 10
                pairs = (batch-mutants)//2
                settings["moga"].update(offspring=batch, crossover=["blend", 0.5, pairs/100],
                                        mutation=["gaussian_one_axis", 0.1, mutants/100],
                                        survivor_limit=100, experimental=True)
                if args.survival.startswith(("nsga2", "hybrid")):
                    settings["moga"]["selection"] = "rank_crowding_tournament"
        config = dict(task=args.task, version=1, algorithm=args.algorithm,
                      dimension=args.dimension, population=100, representation="double",
                      bounds=args.bounds, direction="minimize", targets=[] if args.zdt else [1e-2, 1e-4, 1e-6],
                      repair="clamp" if args.algorithm == "pso" else "clip",
                      prng=args.prng, stop=args.stop, budget=args.budget,
                      gradient=None, **settings[args.algorithm])
    else:
        config = dict(task=args.task, version=1, algorithm=args.algorithm, dimension=args.dimension,
                      population=100, representation="bitstring", selection="bestof2",
                      crossover=[args.crossover, 0.9], mutation=[args.mutation, 0.1],
                      survival=args.survival, prng=args.prng, stop=args.stop,
                      repair=None, gradient=None, budget=args.budget)
        if args.mutation == "multipoint":
            config["allele_mutation_probability"] = 1 / args.dimension
    config_hash = digest(json.dumps(config, sort_keys=True).encode())
    key = dict(configuration=f"{args.task}-{args.algorithm}-v1-" + config_hash, instance=args.dimension,
               seed=args.seed, replicate=0)
    command = [str(worker), str(args.dimension), str(args.budget), str(args.seed),
               args.prng, args.stop, args.task]
    if args.zdt:
        command.append(args.survival)
    elif args.real:
        command.append(args.algorithm)
        if args.algorithm == "de":
            command.extend([str(args.de_f), str(args.de_cr)])
    else:
        command.extend([args.crossover, args.mutation, args.survival])
    manifest = dict(schema="gaul-trial-v1", source=revision or None, configuration=config,
                    configuration_sha256=config_hash, matrix_sha256=file_hash(MATRIX),
                    seed=args.seed, seed_sha256=digest(f"{args.seed}\n".encode()),
                    threads=1, warmups=0, repeats=1, compiler=compiler, flags=flags.strip(),
                    build=build, platform=platform.platform(), cpu=platform.processor()
                    or platform.machine(), python=platform.python_version(),
                    worker_sha256=file_hash(worker), library_sha256=file_hash(Path(library)),
                    cli_sha256=file_hash(Path(__file__)), command=[sys.executable, *sys.argv], worker=command,
                    limits=dict(resident_bytes=2**30, individuals=10000),
                    timing="worker process including startup and event output")
    if args.zdt:
        manifest["analysis"] = {Path(m.__file__).name: file_hash(Path(m.__file__))
                                for m in (indicators, multi)}
    out.mkdir(parents=True, exist_ok=False)
    write_json(out / "manifest.json", manifest)
    with (out / "events.tmp").open("wb") as events, (out / "stderr.txt").open("wb") as log:
        start = time.perf_counter()
        result = subprocess.run(command, stdout=events, stderr=log,
                                env=dict(os.environ, OMP_NUM_THREADS="1", OMP_THREAD_LIMIT="1"))
        elapsed = time.perf_counter() - start
    if not (out / "stderr.txt").stat().st_size:
        (out / "stderr.txt").unlink()
    if args.zdt:
        valid = multi.collect(args, key, elapsed, result.returncode, sha, parts)
    else:
        valid = collect(args, key, elapsed, result.returncode)
    sums = "".join(f"{file_hash(p)}  {p.name}\n" for p in sorted(out.iterdir()))
    (out / "SHA256SUMS").write_bytes(sums.encode())
    return 0 if valid else 1


if __name__ == "__main__":
    try:
        sys.exit(main())
    except (OSError, ValueError) as exc:
        sys.exit(str(exc))
