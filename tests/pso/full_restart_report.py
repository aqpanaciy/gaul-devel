"""Validate and summarise paired public PSO restart runs."""
import argparse
import csv
from itertools import product
from math import isfinite
from pathlib import Path
from statistics import median

FIELDS = "function,dimension,generator,seed,policy,error,calls,restarts,replacements,probes,accepted"
POLICIES = ("none", "partial", "elite", "jump")
SEEDS = range(185301, 185313)
GROUPS = list(product(("schwefel", "shifted"), (20, 40), ("builtin", "mt19937")))


def report(path):
    records = {}
    with path.open(newline="") as stream:
        reader = csv.DictReader(stream)
        if reader.fieldnames != FIELDS.split(","):
            raise ValueError("Unexpected columns")
        for r in reader:
            key = (r["function"], int(r["dimension"]), r["generator"], int(r["seed"]), r["policy"])
            error = float(r["error"])
            calls, resets, fresh, probes, accepted = (
                int(r[k]) for k in ("calls", "restarts", "replacements", "probes", "accepted"))
            # The budget can end on the final probe before the elite slot.
            refreshes = {probes//2000}
            if probes and probes % 2000 == 0:
                refreshes.add(probes//2000-1)
            if (key in records or not isfinite(error) or error < 0 or calls != 500000
                    or not 0 <= accepted <= probes <= calls or not 0 <= resets <= calls
                    or not 0 <= fresh <= calls or (key[-1] != "jump" and probes)
                    or (key[-1] == "none" and (fresh or resets))
                    or (key[-1] == "partial" and fresh != 5*resets)
                    or (key[-1] == "elite" and fresh != 19*resets)
                    # The last Jump series can exhaust the exact budget.
                    # All passes and complete series are multiples of 20.
                    or (key[-1] == "jump" and (
                        probes % 20 or probes > 2000*resets
                        or (resets and probes <= 2000*(resets-1))
                        or fresh not in {19*n for n in refreshes}))):
                raise ValueError(r)
            records[key] = error, resets, probes, accepted
    expected = {(*group, seed, policy) for group, seed, policy in product(GROUPS, SEEDS, POLICIES)}
    if records.keys() != expected:
        raise ValueError("Incomplete or unexpected design")
    print("Function D RNG | median errors (none partial elite jump) | hits | "
          "Jump vs Elite W/L/T | probes accepted rate cost")
    for group in GROUPS:
        rows = [[records[(*group, seed, policy)] for seed in SEEDS] for policy in POLICIES]
        errors = [[r[0] for r in row] for row in rows]
        changes = [a-b for a, b in zip(errors[2], errors[3])]
        wins = sum(d > 1e-10 for d in changes)
        losses = sum(d < -1e-10 for d in changes)
        probes = sum(r[2] for r in rows[3])
        accepted = sum(r[3] for r in rows[3])
        print(*group, "|", *(f"{median(e):.5g}" for e in errors),
              "|", *(sum(x <= 1e-6 for x in e) for e in errors),
              "|", wins, losses, len(SEEDS)-wins-losses,
              "|", probes, accepted, f"{accepted/probes:.4%}" if probes else "-",
              f"{probes/(500000*len(SEEDS)):.2%}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("csv", type=Path)
    report(parser.parse_args().csv)
