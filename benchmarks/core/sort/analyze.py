"""Audit paired K2 data, then report medians across the five independent seeds."""
import argparse
from collections import defaultdict
import csv
import gzip
import hashlib
import io
import json
import math
from pathlib import Path
from statistics import median

BUILDS = ("gcc", "clang", "x86", "x64", "mingw")
SEEDS = [12345678 + i*104729 for i in range(5)]
MODES = ("gaul", "reverse", "insert16", "count", "reuse", "all")
PATTERNS = ("ties65", "unique", "sorted", "reverse", "equal", "binary", "peak", "reverse_ties", "fraction65")
POLICIES = ("survive", "one", "die", "rescore", "best", "pareto")
KEYS = (2, 8, 32, 65, 96, 97, 128, 256, 257, 512)


def require(ok, message):
    if not ok:
        raise ValueError(message)


def matrix(build, series):
    for n in (16, 100, 1000, 10000):
        for p in PATTERNS:
            yield ("full", p, n, 0), MODES
            if series == "initial":
                yield ("partial", p, n, 0), ("gaul",)
            if p in PATTERNS[:2]:
                yield ("blocks", p, n, 0), ("gaul", "ins4", "ins8", "ins16", "ins32", "ins64")
    for n in (128, 512, 1000, 10000):
        for k in KEYS:
            if k <= n:
                for domain in ("fraction", "integer"):
                    yield ("keys", domain, n, k), ("gaul", "count", "all")
    for n in (100, 1000):
        for p in POLICIES:
            yield ("survival", p, n, 0), ("gaul", "count")
        if n == 1000 or series == "initial":
            yield (f"cycle{n}", "OneMax", n, 0), MODES
    if build in ("gcc", "x64"):
        yield ("large", "OneMax", 10000, 0), ("gaul", "count")


def collect(root, revision):
    data = {}
    for build in BUILDS:
        sort = root/build
        item = {"compiler": (sort/"compiler.txt").read_text().strip(),
                "host": json.loads((sort/"host.json").read_bytes()),
                "checks": (sort/"checks.txt").read_text()}
        for series in ("initial", "repeat"):
            files = {}
            for group in sorted({key[0] for key, _ in matrix(build, series)}):
                src = sort
                if series == "repeat":
                    src = root/"repeat"/build
                files[group] = (src/(group+".csv")).read_text(encoding="ascii")
            item[series] = files
        # A first pilot timed single shuffle calls. Keep it as diagnostic
        # evidence and replace complete size strata below 10000 together.
        retry = sort/"partial-small.csv"
        if retry.exists():
            pilot = item["initial"]["partial"]
            item["single_call_pilot"] = pilot
            large = [line for line in pilot.splitlines() if line.startswith("partial,")
                     and line.split(",")[2] == "10000"]
            item["initial"]["partial"] = retry.read_text() + "\n".join(large) + "\n"
        data[build] = item
    return dict(schema="gaul-core-k2-v1", library=revision, builds=data)


def validate(row, group):
    n, mode = int(row["n"]), row["mode"]
    t = float(row["ns"])
    require(0 < t < math.inf, "nonpositive or invalid elapsed time")
    if group == "survival":
        p = row["policy"]
        removed = n if p == "die" else n-1 if p == "one" else 0
        pool = 29*n//10 - removed
        require(int(row["pool"]) == pool and int(row["survivors"]) == (3*n//2 if p == "pareto" else n)
                and int(row["evaluations"]) == (n if p == "rescore" else 0), "survivor invariant")
        parts = [float(row[k]) for k in ("before", "sort", "after")]
        require(min(parts) >= 0 and abs(sum(parts)-t) <= 2, "phase accounting")
        path = "shuffle" if n < (pool-1)//2 else "direct" if mode == "count" else "merge"
        require(row["path"] == path, "survival dispatch")
        return (group, p, n, 0), row["order"], path
    if group.startswith("cycle") or group == "large":
        require(row["sorts"] == "4" and row["shuffle"] == "0" and int(row["events"]) > 0,
                "cycle coverage")
        direct = mode in ("count", "all")
        count = (3 if n == 100 else 4) if direct else 0
        require(int(row["direct"]) == count and row["hash"] == "0", "cycle path")
        path = {0: "merge", 3: "merge+direct", 4: "direct"}[count]
        return (group, "OneMax", n, 0), (row["best"], row["events"]), path
    p, k, path = row["pattern"], int(row["keys"]), row["path"]
    require(row["group"] == group and int(row["keep"]) == (n//3 if group == "partial" else n)
            and int(row["rep"]) == max(1, 10000//n), "sort input")
    require((path == "shuffle") == (group == "partial"), "sort fallback")
    workspace = path in ("merge", "direct", "hash")
    allocations = int(row["rep"]) if workspace and mode not in ("reuse", "all") else 0
    require(int(row["allocations"]) == allocations and (int(row["heap"]) > 0) == workspace,
            "workspace accounting")
    if group in ("full", "blocks"):
        expected = "merge"
        if p in ("sorted", "equal"):
            expected = "ordered"
        elif mode in ("reverse", "all") and p in ("reverse", "reverse_ties"):
            expected = "reverse"
        elif mode in ("count", "all") and n >= 128:
            if p in ("ties65", "binary") or (p == "reverse_ties" and n <= 1024):
                expected = "direct"
            elif p == "fraction65":
                expected = "hash"
        elif n <= 16 and mode in ("all", "insert16", "ins16", "ins32", "ins64"):
            expected = "insert"
        require(path == expected, f"unexpected path {group} {p} {mode} N={n}: {path}")
    if group == "keys":
        expected = "merge"
        if mode != "gaul":
            if p == "integer" and k <= 256:
                expected = "direct"
            if p == "fraction" and n >= 512 and k <= 96:
                expected = "hash"
        require(path == expected, "key threshold")
    return (group, p, n, k), row["order"], path


def aggregate(item, build, series, signatures):
    matrix_cells = dict(matrix(build, series))
    samples = defaultdict(dict)
    for group, raw in item[series].items():
        for r in csv.DictReader(io.StringIO(raw)):
            cell, sig, path = validate(r, group)
            mode = r["mode"]
            pair = int(r["seed"]), int(r["round"])
            require(cell in matrix_cells and mode in matrix_cells[cell]
                    and pair[0] in SEEDS and 0 <= pair[1] < 6, f"unexpected trial {cell}")
            key = cell, pair[0]
            require(signatures.setdefault(key, sig) == sig, f"outcome mismatch {key} {build} {mode}")
            batch = samples[cell, mode]
            require(pair not in batch, f"duplicate trial {cell} {pair}")
            batch[pair] = dict(r, path=path)
    for cell, modes in matrix_cells.items():
        group, case, n, keys = cell
        reference = samples[cell, "gaul"]
        for mode in modes:
            batch = samples[cell, mode]
            require(len(batch) == len(reference) == 30, f"incomplete {build} {cell} {mode}")
            def medians(field):
                return [median(float(batch[s, r][field]) for r in range(6)) for s in SEEDS]
            elapsed = medians("ns")
            ratios = [median(float(batch[s, r]["ns"])/float(reference[s, r]["ns"])
                             for r in range(6)) for s in SEEDS]
            base = [median(float(reference[s, r]["ns"]) for r in range(6)) for s in SEEDS]
            result = dict(series=series, build=build, group=group, case=case, n=n, keys=keys, mode=mode,
                          path="+".join(sorted({r["path"] for r in batch.values()})),
                          ns=median(elapsed), min_seed_ns=min(elapsed), max_seed_ns=max(elapsed),
                          ratio=median(elapsed)/median(base), paired_gain_pct=100*(1-median(ratios)),
                          wins=sum(v < 1 for v in ratios))
            if group == "survival":
                result["sort_ns"] = median(medians("sort"))
                result["sort_pct"] = 100*sum(float(r["sort"]) for r in batch.values())/sum(
                    float(r["ns"]) for r in batch.values())
            yield result


def audit(data):
    require(data["schema"] == "gaul-core-k2-v1" and set(data["builds"]) == set(BUILDS), "schema or builds")
    signatures = {}
    stats = []
    for build in BUILDS:
        item = data["builds"][build]
        require(item["host"]["threads"] == 1 and "Release" in item["compiler"], "build mismatch")
        if "single_call_pilot" in item:
            for r in csv.DictReader(io.StringIO(item["single_call_pilot"])):
                key = (("partial", r["pattern"], int(r["n"]), 0), int(r["seed"]))
                require(signatures.setdefault(key, r["order"]) == r["order"], "pilot tail mismatch")
        checks = item["checks"].splitlines()
        require(item["checks"] == data["builds"]["gcc"]["checks"] and len(checks) == 12,
                f"policy checks {build}")
        for i, line in enumerate(checks):
            policy, user, calls, size = line.split()
            require(policy == POLICIES[i//2] and user == f"custom={i%2}" and
                    (int(calls.split("=")[1]) > 0) == bool(i%2) and
                    size == ("survivors=150" if policy == "pareto" else "survivors=100"),
                    f"callback coverage {build}")
        for series in ("initial", "repeat"):
            stats.extend(aggregate(item, build, series, signatures))
    return stats


def dashboard(summary, destination):
    template = Path(__file__).with_name("dashboard.html.in").read_text(encoding="utf8")
    with summary.open(encoding="ascii", newline="") as stream:
        rows = list(csv.DictReader(stream))
    payload = json.dumps(rows, separators=(",", ":")).replace("<", "\\u003c")
    with destination.open("x", encoding="utf8", newline="\n") as stream:
        stream.write(template.replace("__K2_ROWS__", payload))


def save(data, out):
    stats = audit(data)
    out.mkdir(parents=True, exist_ok=False)
    raw = json.dumps(data, sort_keys=True, separators=(",", ":")).encode()
    with gzip.GzipFile(filename=str(out/"measurements.json.gz"), mode="wb", mtime=0) as f:
        f.write(raw)
    fields = [*stats[0], "sort_ns", "sort_pct"]
    with (out/"summary.csv").open("w", newline="", encoding="ascii") as f:
        writer = csv.DictWriter(f, fieldnames=fields, lineterminator="\n")
        writer.writeheader()
        for row in stats:
            writer.writerow({k: round(v, 6) if isinstance(v, float) else v for k, v in row.items()})
    manifest = dict(schema=data["schema"], library=data["library"], seeds=SEEDS, rounds=6, warmup=1,
                    hosts={a: data["builds"][a]["host"] for a in BUILDS},
                    measurements=len(stats)*30, compilers={a: data["builds"][a]["compiler"] for a in BUILDS})
    (out/"manifest.json").write_bytes((json.dumps(manifest, indent=2)+"\n").encode())
    sums = "".join(f"{hashlib.sha256(p.read_bytes()).hexdigest()}  {p.name}\n" for p in sorted(out.iterdir()))
    (out/"SHA256SUMS").write_bytes(sums.encode())
    print(len(stats)*30, "validated measurements")


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("input", type=Path)
    p.add_argument("out", type=Path)
    p.add_argument("--revision", help="library SHA for a new collection")
    p.add_argument("--html", type=Path, help="write a standalone interactive report outside the dataset")
    args = p.parse_args()
    if args.input.is_dir():
        if not args.revision:
            p.error("specify --revision for a new collection")
        data = collect(args.input, args.revision)
    else:
        data = json.loads(gzip.decompress(args.input.read_bytes()))
    save(data, args.out)
    if args.html:
        dashboard(args.out/"summary.csv", args.html)
