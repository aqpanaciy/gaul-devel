"""Check wall-clock snapshots and record all repetitions for the TSP study."""
import argparse
import csv
import gzip
import io
from pathlib import Path
import subprocess

from compare import LOCAL, METHODS, check_local, require
from instances import cost, instances

BUDGETS = (1, 5, 20)


def measure(exe, g, optimum, seeds, repeat, methods=METHODS):
    data = [f"{len(g)} {seeds}"] + [" ".join(map(str, row)) for row in g] + [str(repeat)]
    mode = "--timed" if methods == METHODS else "--cross-time"
    if methods == LOCAL:
        mode = "--local-time"
    raw = subprocess.check_output([exe, mode], input="\n".join(data) + "\n",
                                  text=True, timeout=120)
    results = {}
    for row in csv.DictReader(io.StringIO(raw)):
        key = int(row["seed"]), row["method"], int(row["ms"])
        require(key not in results, "duplicate snapshot")
        results[key] = row
    require(len(results) == seeds * len(methods) * len(BUDGETS), "snapshot count")
    for seed in range(seeds):
        for method in methods:
            previous, valid, attempts, last = float("inf"), 0, 0, 0
            for ms in BUDGETS:
                row = results[seed, method, ms]
                if methods == LOCAL:
                    check_local(row)
                n, v = int(row["evaluations"]), int(row["valid"])
                require(attempts <= n and valid <= v <= n and v - valid <= n - attempts,
                        "inconsistent prefix counts")
                require(last <= float(row["last_us"]) <= ms * 1000, "late evaluation")
                require(float(row["elapsed_us"]) >= max(BUDGETS) * 1000, "early stop")
                best = int(row["cost"])
                if v:
                    route = list(map(int, row["tour"].split()))
                    require(cost(g, route) == best >= optimum and best <= previous, "bad tour")
                    previous = best
                else:
                    require(best == -1 and not row["tour"], "bad missing result")
                valid, attempts, last = v, n, float(row["last_us"])
                yield row


def run(exe, full):
    with Path(__file__).with_name("optima.csv").open() as f:
        refs = list(csv.DictReader(f))
    graphs = list(instances())
    require(len(refs) == len(graphs) == 36, "missing graphs")
    for repeat in range(3 if full else 1):
        for (family, n, index, g), ref in zip(graphs, refs):
            if not full and (index or n not in (10, 64) or family != "sparse"):
                continue
            optimum = int(ref["optimum"])
            require((family, n, index) == (ref["family"], int(ref["n"]), int(ref["instance"]))
                    and cost(g, list(map(int, ref["tour"].split()))) == optimum, "reference")
            for row in measure(exe, g, optimum, 30 if full else 1, repeat):
                yield dict(family=family, n=n, instance=index, optimum=optimum,
                           repeat=repeat, **row)
            print(repeat, family, n, index, "verified", flush=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("executable")
    parser.add_argument("--report", type=Path, help="write a new gzip CSV with all trials")
    args = parser.parse_args()
    if args.report:
        with gzip.open(args.report, "xt", encoding="ascii", newline="") as output:
            writer = None
            for record in run(args.executable, True):
                if writer is None:
                    writer = csv.DictWriter(output, fieldnames=list(record), lineterminator="\n")
                    writer.writeheader()
                writer.writerow(record)
    else:
        list(run(args.executable, False))
