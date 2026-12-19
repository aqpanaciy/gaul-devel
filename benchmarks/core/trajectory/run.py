"""Capture sequential K5 event streams and compare independent builds."""
import argparse
import csv
import gzip
import hashlib
import json
import platform
import re
import struct
import subprocess
import sys
import tempfile
from collections import Counter
from pathlib import Path

BINARY = ["onemax", "mt19937", "leadingones", "royalroad8", "trap5"]
CASES = BINARY + ["survive", "one_parent", "rescore", "reject", "climb",
                  "best_set", "rosenbrock", "zdt3"]
REAL = {"best_set", "rosenbrock", "zdt3"}
SEEDS = [12345678, 12450407, 12555136]
FIELDS = "generation event id rank mother father size free_index calls genome fitness vector rng".split()
K4 = Path(__file__).resolve().parents[3] / "docs/benchmark/0.1853/core/k4"


def check(ok, why):
    if not ok:
        raise ValueError(why)


def sha(data):
    return hashlib.sha256(data).hexdigest()


def write(path, rows):
    with path.open("w", newline="", encoding="utf-8") as file:
        writer = csv.DictWriter(file, fieldnames=list(rows[0]), lineterminator="\n")
        writer.writeheader()
        writer.writerows(rows)


def first(left, right):
    """Report the first differing field, including missing events."""
    for index in range(max(len(left), len(right))):
        x = left[index] if index < len(left) else None
        y = right[index] if index < len(right) else None
        if x == y:
            continue
        row = x or y
        result = dict(record=index+1, generation=row[0], event=row[1], id=row[2], rank=row[3])
        if not x or not y:
            return dict(result, field="length", expected=len(left), actual=len(right))
        for name, a, b in zip(FIELDS, x, y):
            if a == b:
                continue
            if name in ("genome", "vector", "rng") and len(a) == len(b):
                width = 2 if name == "rng" else 16 if len(a) > 256 or name == "vector" else 1
                pos = next(i for i in range(len(a)) if a[i] != b[i])//width
                a, b = [v[pos*width:(pos+1)*width] for v in (a, b)]
                name += f"[{pos}]"
            return dict(result, field=name, expected=a, actual=b)
    return None


def equal(left, right, label):
    diff = first(left, right)
    check(diff is None, (label, diff))


def executable(build, name):
    return (build / (name + (".exe" if sys.platform == "win32" else ""))).resolve()


def invoke(build, case, seed, n, action="run", cwd=None):
    cmd = [executable(build, "trajectory"), case, str(seed), action, str(n)]
    text = subprocess.check_output(cmd, cwd=cwd, text=True, timeout=120)
    rows = [line.split(",") for line in text.splitlines()]
    check(rows and all(len(r) == len(FIELDS) for r in rows), cmd)
    return rows


def encode(rows):
    return "".join(",".join(r)+"\n" for r in rows).encode("ascii")


def load(path):
    with gzip.open(path, "rt", encoding="ascii") as file:
        rows = [line.rstrip("\n").split(",") for line in file]
    check(rows and all(len(r) == len(FIELDS) for r in rows), path)
    return rows


def boundaries(rows):
    return [i for i, r in enumerate(rows) if r[1] == "boundary"]


def quality(build, case, seed, rows):
    task, rng = ("onemax", "mt19937") if case == "mt19937" else (case, "builtin")
    result = subprocess.check_output([executable(build, "gaul_benchmark"),
        "65" if task == "trap5" else "64", "670", str(seed), rng, "fixed", task,
        "doublepoints", "singlepoint", "parents_die"], text=True, timeout=60).splitlines()
    check(result[-1].startswith("end 670 ") and result[-1].endswith(" budget"), result[-1])
    check(result[-2].split()[-1] == rows[-101][-1], "quality PRNG")
    snapshots = [r.split()[3:] for r in result if r.startswith("population ")]
    check(snapshots == [[r[9] for r in rows[i+1:i+101]] for i in boundaries(rows)[::3]],
          "quality genomes")


def mix(values):
    h = 14695981039346656037
    for value in values:
        h = ((h ^ value)*1099511628211) & ((1 << 64)-1)
    return f"{h:016x}"


def k4_check(case, n, seed, rows, prior):
    ref = prior.get((case, n, seed))
    if not ref:
        return 0
    check(len(ref) == len(boundaries(rows)), case)
    for i, old in zip(boundaries(rows), ref):
        gen, size, calls = (rows[i][j] for j in (0, 6, 8))
        check((gen, size, calls) == tuple(old[k] for k in ("generation", "size", "calls")), old)
        values = []
        for r in rows[i+1:i+1+int(size)]:
            if case in REAL:
                words = r[9]+r[11]
                values.extend(int(words[j:j+16], 16) for j in range(0, len(words), 16))
            else:
                values.append(int(r[9][::-1], 2))
            values.append(int(r[10], 16))
        state = bytes.fromhex(rows[i][-1])
        rng = struct.unpack(f"<{len(state)//4-3}Iiii", state)
        check(mix(values) == old["population"] and mix(rng) == old["rng"], (case, old))
    return len(ref)


def audit(case, n, rows):
    events = Counter(r[1] for r in rows)
    b = boundaries(rows)
    check(len(b) == 4 + (case == "climb"), case)
    for g, i in enumerate(b):
        size = int(rows[i][6])
        check(int(rows[i][0]) == g and rows[i][-1] and size >= n, rows[i][:9])
        members = rows[i+1:i+1+size]
        check(len({r[2] for r in members}) == size, "duplicate ID")
        for rank, r in enumerate(members):
            check(r[1] == "member" and int(r[3]) == rank and int(r[2]) >= 0 and
                  r[9] and r[10] and bool(r[11]) == (case in ("best_set", "zdt3")), r)
    check(events["seed"] == n and events["stop_one"] == events["stop_two"] == 3, case)
    check(events["select_two"] == events["son"] == events["daughter"] == 27*n//10, events)
    check(events["select_one"] == events["mutate"] == 3*n//10, events)
    check(events["reject"] == (57*n//100 if case == "reject" else 0), events)
    check(events["local"] == events["flip"] == (n if case == "climb" else 0), events)
    check(events["evaluate"]+events["reject"]+events["local"] == int(rows[-1][8]), events)
    seen, released, reused = set(), set(), 0
    for i, r in enumerate(rows):
        if r[1] in ("seed", "daughter", "son", "mutate"):
            check(r[2] not in seen, r)
            seen.add(r[2])
            reused += r[2] in released
        elif r[1] == "release" and r[2] in seen:
            seen.remove(r[2])
            released.add(r[2])
        elif r[1] in ("select_one", "select_two"):
            check(r[4] in seen and (r[1] == "select_one" or r[5] in seen), r)
            for j in range(1, 2 if r[1] == "select_one" else 3):
                check(rows[i+j][4:6] == r[4:6], r)
    check(reused > 0, "ID reuse")
    return events, reused


def resume(control, candidate, case, seed, rows):
    with tempfile.TemporaryDirectory() as work:
        prefix = invoke(control, case, seed, 100, "save", work)
        suffix = invoke(candidate, case, seed, 100, "resume", work)
        equal(rows[:boundaries(rows)[1]+101], prefix, "save")
        equal(rows[boundaries(rows)[1]:], suffix, "resume")


def negative(build, seed, rows):
    swapped = invoke(build, "onemax", seed, 100, "swap")
    i = boundaries(rows)[1]+1
    original = rows[i:i+100]
    altered = swapped[i:i+100]
    check(original[0] == altered[0] and [r[10] for r in original] == [r[10] for r in altered],
          "fitness changed")
    changed = [j for j in range(100) if original[j][2] != altered[j][2]]
    check(len(changed) == 2 and altered[changed[0]][2] == original[changed[1]][2] and
          altered[changed[1]][2] == original[changed[0]][2], changed)
    diff = first(rows, swapped)
    check(diff and diff["field"] == "id" and diff["generation"] == "1" and
          int(diff["rank"]) == changed[0], diff)
    return diff


def collect(control, candidate, out, revision, archive, k4, candidate_revision=None):
    candidate_revision = candidate_revision or revision
    for rev in (revision, candidate_revision):
        check(re.fullmatch("[0-9a-f]{40}", rev), "expected full Git revision")
    out.mkdir(parents=True)
    archive.mkdir(parents=True)
    prior = {}
    if k4:
        with (K4 / k4 / "trace.csv").open(newline="") as stream:
            for r in csv.DictReader(stream):
                if r["sin"] == "0":
                    prior.setdefault((r["case"], int(r["n"]), int(r["seed"])), []).append(r)
    runs, checkpoints, faults = [], [], []
    for case in CASES:
        print(case, flush=True)
        for n in ([100, 1000] if case in ("onemax", "rosenbrock") else [100]):
            for seed in SEEDS:
                key = dict(case=case, n=n, seed=seed)
                rows = invoke(control, case, seed, n)
                other = invoke(candidate, case, seed, n)
                equal(rows, other, key)
                counts, reused = audit(case, n, rows)
                matches = k4_check(case, n, seed, rows, prior)
                if k4 and case in ("onemax", "rescore", "reject", "climb", "rosenbrock", "zdt3"):
                    check(matches == 4 + (case == "climb"), ("missing K4 reference", key))
                binary = case in BINARY and n == 100
                if binary:
                    quality(control, case, seed, rows)
                    quality(candidate, case, seed, other)
                    resume(control, candidate, case, seed, rows)
                if case == "onemax" and n == 100:
                    faults.append(dict(key, **negative(candidate, seed, rows)))
                data = encode(rows)
                (archive / f"{case}-{n}-{seed}.csv.gz").write_bytes(gzip.compress(data, mtime=0))
                runs.append(dict(key, events=len(rows), calls=rows[-1][8], releases=counts["release"],
                                 reused=reused, quality=int(binary), resumed=int(binary),
                                 k4=matches, sha256=sha(data)))
                for i in boundaries(rows):
                    r = rows[i]
                    checkpoints.append(dict(key, generation=r[0], size=r[6], calls=r[8],
                        state_sha256=sha(bytes.fromhex(r[-1])),
                        members_sha256=sha(encode(rows[i+1:i+1+int(r[6])]))))
    for name, data in (("runs", runs), ("trace", checkpoints), ("negative", faults)):
        write(out / (name+".csv"), data)
    def build_info(b, rev):
        library = b / ("gaul.dll" if sys.platform == "win32" else "library/libgaul.so")
        return dict(revision=rev, compiler=(b / "compiler.txt").read_text().strip(),
                    library=sha(library.read_bytes()),
                    worker=sha(executable(b, "trajectory").read_bytes()))
    manifest = dict(schema="gaul-core-k5-v1", platform=platform.platform(), seeds=SEEDS,
                    generations=3, threads=1, control=build_info(control, revision),
                    candidate=build_info(candidate, candidate_revision),
                    fields=FIELDS, k4=k4)
    (out / "manifest.json").write_bytes((json.dumps(manifest, indent=2)+"\n").encode())
    sums = "".join(f"{sha(p.read_bytes())}  {p.name}\n" for p in sorted(out.iterdir()))
    (out / "SHA256SUMS").write_bytes(sums.encode())


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    for arg in ("control", "candidate", "out", "archive"):
        parser.add_argument(arg, type=Path)
    parser.add_argument("--revision", required=True)
    parser.add_argument("--candidate-revision")
    parser.add_argument("--k4", choices=["gcc", "msvc"])
    collect(**vars(parser.parse_args()))
