"""Replay fixed-budget study records through the installed GAUL shared library."""
import argparse
import csv
import ctypes as c
import gzip
from pathlib import Path

from compare import require
from instances import cost, instances
from tsplib_cases import cases


class Options(c.Structure):
    _fields_ = [("evaporation", c.c_double)] + [
        (field, c.c_uint32) for field in
        ("seed", "ants", "attempts", "two_opt_tours", "two_opt_probes")]


class Result(c.Structure):
    _fields_ = [(field, c.c_uint64) for field in ("cost", "probes", "moves")] + [
        (field, c.c_uint32) for field in ("attempts", "feasible", "best_attempt")]


def replay(lib, inputs, dataset):
    graphs = {(name, n, i): graph for name, n, i, graph in inputs}
    matrices = {key: (c.c_int * (key[1] ** 2))(*(w for row in g for w in row))
                for key, g in graphs.items()}
    options = Options()
    lib.ga_aco_tsp_defaults(c.byref(options))
    methods = ("aco", "aco_2opt")
    expected = {(key, seed, m) for key in graphs for seed in range(30) for m in methods}
    count = len(expected)
    with gzip.open(dataset, "rt", encoding="ascii") as f:
        for row in csv.DictReader(f):
            method = row["method"]
            if method not in methods:
                continue
            n = int(row["n"])
            key = row["family"], n, int(row["instance"])
            options.seed = int(row["seed"])
            trial = key, options.seed, method
            expected.remove(trial)
            options.two_opt_tours, options.two_opt_probes = (
                (512, 32) if method == "aco_2opt" else (0, 0))
            tour = (c.c_int * n)()
            result = Result()
            status = lib.ga_aco_tsp(n, matrices[key], n*n, c.byref(options), tour, n,
                                    c.byref(result))
            require(status == 0 and list(tour) == list(map(int, row["tour"].split()))
                    and cost(graphs[key], list(tour)) == result.cost == int(row["cost"])
                    and result.attempts == int(row["evaluations"])
                    and result.feasible == int(row["valid"])
                    and result.best_attempt == int(row["first_best"])
                    and result.probes == int(row["probes"])
                    and result.moves == int(row["moves"]), f"API mismatch at {trial}")
    require(not expected, "missing ACO records")
    print(dataset.name, count, "matches", flush=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("library", type=Path)
    parser.add_argument("--tsplib", type=Path, help="also replay the ten TSPLIB instances")
    args = parser.parse_args()
    docs = Path(__file__).resolve().parents[2] / "docs"
    lib = c.CDLL(str(args.library.resolve()))
    lib.ga_aco_tsp_defaults.argtypes = [c.POINTER(Options)]
    lib.ga_aco_tsp_defaults.restype = None
    lib.ga_aco_tsp.argtypes = [c.c_int, c.POINTER(c.c_int), c.c_size_t, c.POINTER(Options),
                              c.POINTER(c.c_int), c.c_size_t, c.POINTER(Result)]
    lib.ga_aco_tsp.restype = c.c_int
    replay(lib, instances(), docs / "tsp-local-fixed.csv.gz")
    if args.tsplib:
        replay(lib, cases(args.tsplib)[0], docs / "tsp-tsplib-fixed.csv.gz")
