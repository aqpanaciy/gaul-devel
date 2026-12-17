"""Verify the bundled TSP instance and replay both methods without timing fields."""
import argparse
import csv
import io
import itertools
from pathlib import Path
import statistics
import subprocess


def require(condition, message):
    if not condition:
        raise ValueError(message)


def main(executable, report):
    data = Path(__file__).with_name("graph.txt").read_text(encoding="ascii")
    graph = [list(map(int, row.split())) for row in data.splitlines()]
    require(len(graph) == 10 and all(len(row) == 10 for row in graph), "matrix shape")
    require(all(graph[i][j] == graph[j][i] >= 0 for i in range(10)
                for j in range(10)), "expected a complete symmetric graph")

    def cost(path):
        return sum(graph[path[i-1]][v] for i, v in enumerate(path))

    optimum = min(cost((0,) + tail) for tail in itertools.permutations(range(1, 10)))
    require(optimum == 121, "unexpected optimum")

    times = {}

    def run():
        raw = subprocess.check_output([executable], input=data, text=True)
        rows = list(csv.DictReader(io.StringIO(raw)))
        require(len(rows) == 60, "incomplete run")
        values = {}
        for row in rows:
            key = int(row["seed"]), row["method"]
            require(key not in values, "duplicate trial")
            path = list(map(int, row["tour"]))
            require(sorted(path) == list(range(10)), "invalid permutation")
            length = cost(path)
            require(length == int(row["cost"]) >= optimum, "invalid tour cost")
            require(length - optimum == int(row["gap"]), "wrong gap")
            require(int(row["valid"]) == int(row["evaluations"]) == 128, "budget")
            require(1 <= int(row["first_best"]) <= 128, "first best")
            elapsed = float(row.pop("elapsed_us"))
            require(elapsed >= 0, "time")
            times.setdefault(key, []).append(elapsed)
            values[key] = row
        return values

    records = run()
    for _ in range(10 if report else 1):
        require(records == run(), "non-repeatable results")
    for method in ("aco", "greedy"):
        keys = [(s, method) for s in range(30)]
        gaps = [int(records[k]["gap"]) for k in keys]
        hits = [int(records[k]["first_best"]) for k in keys if int(records[k]["gap"]) == 0]
        print(method, "hits", gaps.count(0), "mean gap", statistics.mean(gaps),
              "median gap", statistics.median(gaps), "worst", max(gaps))
        print("hits at 8/16/32/64/128", [sum(i <= n for i in hits) for n in (8, 16, 32, 64, 128)],
              "median first hit", statistics.median(hits) if hits else "none",
              "median us", statistics.median(statistics.median(times[k]) for k in keys))
    if report:
        with report.open("x", encoding="ascii", newline="") as output:
            writer = csv.DictWriter(output, fieldnames="seed method cost gap valid evaluations first_best elapsed_us tour".split(),
                                    lineterminator="\n")
            writer.writeheader()
            for key, row in records.items():
                writer.writerow(dict(row, elapsed_us=f"{statistics.median(times[key]):.3f}"))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("executable")
    parser.add_argument("--report", type=Path, help="write a new CSV with median times from 11 runs")
    args = parser.parse_args()
    main(args.executable, args.report)
