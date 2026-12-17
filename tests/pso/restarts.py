"""Paired restart policies on three multimodal objectives."""
import argparse
from itertools import product
from pathlib import Path

import landscapes
from race import run

FUNCTIONS = ("rastrigin", "shifted", "schwefel")
SEEDS = range(152, 164)

SOLVERS = ("pso-hill", "cma")
POLICIES = ("base", "fresh", "elite", "jump")
METHODS = tuple(f"{m}/{p}" for m, p in product(SOLVERS, POLICIES))


def trial(exe, d, seed, method, f, timed):
    solver, policy = method.split("/")
    return run(exe, "", d, seed, solver, f, timed, POLICIES.index(policy))


def schedule(lane):
    return landscapes.schedule(lane, FUNCTIONS, SEEDS, METHODS, 18521)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("exe")
    parser.add_argument("out", type=Path)
    parser.add_argument("lane", type=int, choices=landscapes.LANES)
    args = parser.parse_args()
    args.out.mkdir(exist_ok=True)
    landscapes.measure(args.exe, args.out, args.lane, METHODS, schedule, trial, 151)
