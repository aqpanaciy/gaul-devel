"""Reduce one sequential MOGA event stream without scoring any genome again."""
from collections import Counter
import csv
import hashlib
import math

from .indicators import front, quality


def digest(data):
    return hashlib.sha256(data).hexdigest()


def table(path, rows):
    with path.open("w", newline="", encoding="utf-8") as f:
        writer = csv.DictWriter(f, fieldnames=rows[0], lineterminator="\n")
        writer.writeheader()
        writer.writerows(rows)


def diversity(members):
    if len(members) < 2:
        return None
    axes = list(zip(*(map(float, member.split(",")) for member in members)))
    squared = 0.0
    for axis in axes:
        mean = math.fsum(axis) / len(axis)
        squared += math.fsum((x-mean)**2 for x in axis)
    return math.sqrt(2 * squared / ((len(members)-1) * len(axes)))


def counts(points):
    raw = sum(points.values())
    return dict(nondominated=raw, unique=len(points),
                duplicate_fraction=(raw-len(points))/raw if raw else None)


def collect(args, key, elapsed, code, sha, parts):
    out = args.out
    calls = size = peak = rss = repairs = streams = completed = 0
    generation = distance = None
    operators = dict(crossover_children=None, mutation_children=None)
    archive = Counter()
    survivors = {}
    status = "worker"
    trace, metrics = [], []
    checkpoints = {1, 100, 1000, 10000, args.budget}
    saved = set()

    def record(event, pop=None, stream=None):
        trace.append(dict(key, event=event, calls=calls, generation=generation,
                          best=None, genome=None, population_sha256=pop, stream_sha256=stream,
                          size=size, peak_bytes=rss, **counts(survivors)))

    def checkpoint():
        if calls in saved:
            return
        saved.add(calls)
        # Discarded points stay dominated at every later checkpoint.
        current = front(archive)
        archive.clear()
        archive.update(current)
        for kind, points in (("archive", current), ("survivors", survivors)):
            for i, ((x, y), copies) in enumerate(points.items()):
                writer.writerow([*key.values(), calls, kind, i, format(x, ".17g"), format(y, ".17g"),
                                 copies, 1, sha])
            metrics.append(dict(key, calls=calls, kind=kind, generation=generation,
                                survivor_calls=completed, size=size, **counts(points),
                                **quality(points, parts)))
        record("checkpoint")

    with (out / "events.tmp").open(encoding="ascii") as events, (
            out / "front.csv").open("w", newline="", encoding="utf-8") as f:
        writer = csv.writer(f, lineterminator="\n")
        writer.writerow([*key, "calls", "kind", "member_id", "f1", "f2", "multiplicity",
                         "reference_version", "reference_sha256"])
        for line in events:
            fields = line.split()
            tag = fields[0]
            if tag == "point":
                # Wait until any generation boundary at this call has been read.
                if calls in checkpoints:
                    checkpoint()
                calls += 1
                archive[tuple(map(float, fields[1:]))] += 1
                if calls % 10000 == 0:
                    archive = Counter(front(archive))
            elif tag == "survivors":
                generation, completed, rss = map(int, fields[1:4])
                if completed != calls or len(fields) % 2:
                    raise ValueError("invalid survivor batch")
                size = (len(fields)-4)//2
                values = map(float, fields[4:])
                survivors = front(zip(values, values))
                record("generation")
            elif tag == "population":
                members = fields[3:]
                if fields[1] == "final":
                    if len(members) != size:
                        raise ValueError("inconsistent final population")
                    distance = diversity(members)
                record(fields[1], pop=digest(" ".join(members).encode()))
            elif tag == "stream":
                streams += 1
                record("stream_start" if streams == 1 else "stream_end",
                       stream=digest(bytes.fromhex(fields[2])))
            elif tag == "operators":
                operators = dict(crossover_children=int(fields[1]), mutation_children=int(fields[2]))
            elif tag == "targets":
                repairs = int(fields[-1])
            elif tag == "end":
                actual, _, peak, rss = map(int, fields[1:5])
                status = fields[5]
                if actual != calls:
                    status = "invalid"
                    calls = actual
            else:
                raise ValueError("unexpected MOGA event")
        if code or streams != 2:
            status = "worker"
        if calls > args.budget or (status == "budget" and calls != args.budget):
            status = "invalid"
        checkpoint()
        record(status)
    valid = status == "budget"
    for row in metrics:
        row.update(total=1, valid=int(valid), invalid=int(not valid), status=status)
    table(out / "trace.csv", trace)
    table(out / "summary.csv", metrics)
    table(out / "runs.csv", [dict(key, objective=args.task+"-v1", budget=args.budget,
          calls=calls, gradients=0, status=status, first_hit=None, best=None, error=None,
          seconds=elapsed, size=size, diversity=distance, peak_size=peak, peak_bytes=rss,
          failure=None if valid else status, worker_exit=code, repairs=repairs,
          generation=generation, survivor_calls=completed, **counts(survivors), **operators)])
    (out / "report.md").write_bytes((
        f"# {args.task} / {args.survival}\n\nSeed {args.seed}. {status} after {calls} of "
        f"{args.budget} calls. Worker time {elapsed:.6f} s. Peak {peak} individuals, {rss} bytes.\n\n"
        f"Last completed population at {completed} calls. See summary.csv for both fronts. "
        "One trial. Compare archives at equal costs only and exclude failed trials. "
        "See manifest.json for the command and build.\n").encode())
    if valid:
        (out / "events.tmp").unlink()
    return valid
