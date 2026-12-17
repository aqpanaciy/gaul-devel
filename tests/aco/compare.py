"""Run the TSP comparison, validating each row against an independent tour."""
import argparse
import csv
import io
import statistics
import subprocess
from pathlib import Path

from instances import cost, instances

METHODS = ("aco", "greedy", "ga", "ga_greedy")
LOCAL = ("aco", "aco_2opt", "ga_greedy", "ga_greedy_2opt", "erx_greedy", "erx_greedy_2opt")


def require(ok, message):
    if not ok:
        raise ValueError(message)


def check_local(row):
    probes, moves = int(row["probes"]), int(row["moves"])
    quota = 32 * min(512, int(row["valid"])) if row["method"].endswith("_2opt") else 0
    require(probes == quota and 0 <= moves <= probes, "invalid 2-opt counters")


def check_trial(row, g, optimum):
    valid, first = int(row["valid"]), int(row["first_best"])
    require(int(row["evaluations"]) == 2048 and 0 <= valid <= 2048, "budget")
    best = int(row["cost"])
    if valid:
        path = list(map(int, row["tour"].split()))
        require(cost(g, path) == best >= optimum and 1 <= first <= 2048, "invalid tour")
    else:
        require(not row["tour"] and best == -1 and first == 0, "infeasible record")
    previous = float("inf")
    for limit, field in [(128, "at128"), (512, "at512"), (2048, "cost")]:
        value = int(row[field])
        require(value == -1 or value >= optimum, "below optimum")
        value = float("inf") if value == -1 else value
        require(value <= previous, "incumbent lost")
        require(not valid or (value == best) == (first <= limit), "wrong first best")
        previous = value


def trial(exe, g, optimum, seeds, methods=METHODS):
    data = [f"{len(g)} {seeds}"] + [" ".join(map(str, row)) for row in g]
    mode = "--compare" if methods == METHODS else "--cross"
    if methods == LOCAL:
        mode = "--local"
    output = subprocess.check_output([exe, mode], input="\n".join(data) + "\n",
                                     text=True, timeout=180)
    results, times = {}, {}
    for row in csv.DictReader(io.StringIO(output)):
        key = int(row["seed"]), row["method"]
        require(key not in results, "duplicate trial")
        times[key] = float(row.pop("elapsed_us"))
        require(times[key] >= 0, "negative time")
        check_trial(row, g, optimum)
        if methods == LOCAL:
            check_local(row)
        results[key] = row
    require(set(results) == {(s, m) for s in range(seeds) for m in methods}, "missing run")
    return results, times


def run(exe, report):
    with Path(__file__).with_name("optima.csv").open() as f:
        refs = list(csv.DictReader(f))
    graphs = list(instances())
    require(len(graphs) == len(refs) == 36, "missing instance")
    rows = []
    for (family, n, index, g), ref in zip(graphs, refs):
        require((ref["family"], int(ref["n"]), int(ref["instance"])) ==
                (family, n, index), "wrong reference")
        optimum = int(ref["optimum"])
        require(cost(g, list(map(int, ref["tour"].split()))) == optimum, "reference cost")
        if not report and index:
            continue
        seeds = 30 if report else 1
        results, t = trial(exe, g, optimum, seeds)
        times = [t]
        for _ in range(2 if report else 1):
            repeated, t = trial(exe, g, optimum, seeds)
            require(repeated == results, "unstable replay")
            times.append(t)
        for key in sorted(results):
            row = results[key]
            if family != "sparse":
                require(int(row["valid"]) == 2048, "invalid complete-graph tour")
            rows.append(dict(family=family, n=n, instance=index, optimum=optimum,
                             **row, elapsed_us=statistics.median(t[key] for t in times)))
        print(family, n, index, "verified", flush=True)
    if report:
        with report.open("x", encoding="ascii", newline="") as output:
            writer = csv.DictWriter(output, fieldnames=list(rows[0]), lineterminator="\n")
            writer.writeheader()
            writer.writerows(rows)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("executable")
    parser.add_argument("--report", type=Path, help="run all seeds and save a new CSV")
    args = parser.parse_args()
    run(args.executable, args.report)
