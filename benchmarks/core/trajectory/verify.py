"""Verify event archives, compare earlier controls, or locate the first mismatch."""
import argparse
import csv
import json
from pathlib import Path

from run import (BINARY, CASES, FIELDS, K4, REAL, SEEDS, audit, boundaries, check,
                 encode, first, load, mix, sha, write)


def read(path):
    with path.open(newline="") as stream:
        return list(csv.DictReader(stream))


def key(row):
    return row["case"], int(row["n"]), int(row["seed"])


def verify(root, archive):
    files = {"manifest.json", "runs.csv", "trace.csv", "negative.csv"}
    for entry in (root / "SHA256SUMS").read_text().splitlines():
        digest, name = entry.split()
        check(name in files and digest == sha((root / name).read_bytes()), name)
        files.remove(name)
    check(not files, files)
    info = json.loads((root / "manifest.json").read_text())
    check(info["schema"] == "gaul-core-k5-v1" and info["fields"] == FIELDS, "schema")
    runs, trace = read(root / "runs.csv"), read(root / "trace.csv")
    expected = {(c, n, s) for c in CASES for s in SEEDS for n in
                ([100, 1000] if c in ("onemax", "rosenbrock") else [100])}
    check(len(runs) == len(expected) and set(map(key, runs)) == expected, "matrix")
    faults = read(root / "negative.csv")
    check([int(r["seed"]) for r in faults] == SEEDS and
          all(r["field"] == "id" and r["generation"] == "1" and r["expected"] != r["actual"]
              for r in faults), "tie swap")
    checkpoints = {(key(r), int(r["generation"])): r for r in trace}
    check(len(checkpoints) == len(trace), "duplicate checkpoint")
    for r in runs:
        k = case, n, seed = key(r)
        binary = case in BINARY and n == 100
        check(int(r["quality"]) == int(r["resumed"]) == int(binary), k)
        for g in range(4 + (case == "climb")):
            check((k, g) in checkpoints, (k, g))
    check(len(trace) == sum(4 + (r["case"] == "climb") for r in runs), "extra checkpoint")
    print(root, len(runs), "runs,", len(trace), "boundaries OK")
    if not archive:
        return
    host = info["k4"]
    if host:
        k1 = {(r["id"], r["generation"]): r for r in read(K4.parent/"k1"/host/"trace.csv")}
        champions = {r["id"]: r for r in read(K4.parent/"k1"/host/"runs.csv")}
        k3 = {(r["n"], r["seed"]): r for r in read(K4.parent/"k3"/host/"trace.csv")
              if r["phase"] == "silent"}
    for r in runs:
        k = case, n, seed = key(r)
        rows = load(archive / f"{case}-{n}-{seed}.csv.gz")
        check(sha(encode(rows)) == r["sha256"] and len(rows) == int(r["events"]), k)
        counts, reused = audit(case, n, rows)
        check(counts["release"] == int(r["releases"]) and reused == int(r["reused"]), k)
        for i in boundaries(rows):
            b = rows[i]
            cp = checkpoints[k, int(b[0])]
            members = rows[i+1:i+1+int(b[6])]
            check(cp["state_sha256"] == sha(bytes.fromhex(b[-1])) and
                  cp["members_sha256"] == sha(encode(members)) and
                  (cp["calls"], cp["size"]) == (b[8], b[6]), k)
            if host and case == "onemax":
                values = [(int(m[9][::-1], 2), m[9].count("1")) for m in members]
                if seed == SEEDS[0]:
                    old = k1[f"{n}-3-{seed}-trace", b[0]]
                    check(old["population"] == mix(x for pair in values for x in pair)
                          and old["calls"] == b[8], ("K1", k))
                if b[0] == "3":
                    best = champions[f"{n}-3-{seed}-clean"]
                    check((int(best["genome"], 16), int(best["best"])) == values[0], ("K1 best", k))
                    check(k3[str(n), str(seed)]["digest"] == mix(x for pair in values
                          for x in reversed(pair)), ("K3", k))
    print("All archived events verified")


def compare(left, right, path):
    names = sorted(p.name for p in left.glob("*.csv.gz"))
    check(names and names == sorted(p.name for p in right.glob("*.csv.gz")), "matrix")
    results = []
    for name in names:
        a, b = load(left/name), load(right/name)
        diff = first(a, b)
        case, n, seed = name.split(".")[0].split("-")
        structural = len(a) == len(b) and all(x[:9] == y[:9] and x[-1] == y[-1]
                                                for x, y in zip(a, b))
        results.append(dict(case=case, n=n, seed=seed, exact=int(not diff),
                            structure_equal=int(structural),
                            genome_changes=sum(x[9] != y[9] for x, y in zip(a, b)),
                            fitness_changes=sum(x[10] != y[10] for x, y in zip(a, b)),
                            vector_changes=sum(x[11] != y[11] for x, y in zip(a, b)),
                            rng_equal=int([r[-1] for r in a if r[1] == "boundary"] ==
                                          [r[-1] for r in b if r[1] == "boundary"]),
                            **(diff or dict(record="", generation="", event="", id="",
                                            rank="", field="", expected="", actual=""))))
    write(path, results)
    print(sum(r["exact"] for r in results), "/", len(results), "exact")
    check(all(r["exact"] or (r["case"] in REAL and r["structure_equal"]) for r in results),
          "binary or structural mismatch")


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    sub = parser.add_subparsers(dest="action", required=True)
    audit_args = sub.add_parser("verify")
    audit_args.add_argument("bundle", type=Path)
    audit_args.add_argument("--archive", type=Path)
    for name in ("diff", "compare"):
        cmd = sub.add_parser(name)
        cmd.add_argument("left", type=Path)
        cmd.add_argument("right", type=Path)
        if name == "compare":
            cmd.add_argument("out", type=Path)
    args = parser.parse_args()
    if args.action == "verify":
        verify(args.bundle, args.archive)
    elif args.action == "compare":
        compare(args.left, args.right, args.out)
    else:
        mismatch = first(load(args.left), load(args.right))
        print(json.dumps(mismatch))
        raise SystemExit(int(mismatch is not None))
