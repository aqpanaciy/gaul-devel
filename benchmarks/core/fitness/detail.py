"""Replay native real-valued cases and compare individual callback inputs and outputs."""
import argparse
import csv
import struct
import subprocess
from pathlib import Path

from run import CASES, check, write


def capture(worker, bundle, out):
    out.mkdir(parents=True)
    with (bundle / "runs.csv").open(newline="") as stream:
        for r in csv.DictReader(stream):
            case = r["case"]
            if case not in ("rosenbrock", "zdt3") or r["sin"] != "0":
                continue
            path = out / f"{case}-{r['n']}-{r['seed']}.bin"
            result = subprocess.check_output([worker, r["n"], r["seed"], str(CASES.index(case)),
                                              "0", path], text=True).split(",")
            check(result[2:4] == [r["calls"], r["final"]], path)


def compare(left, right, out):
    files = sorted(p.name for p in left.glob("*.bin"))
    check(files and files == sorted(p.name for p in right.glob("*.bin")), "different matrices")
    rows = []
    for name in files:
        case, n, seed = Path(name).stem.split("-")
        dims, scores = (20, 1) if case == "rosenbrock" else (30, 3)
        record = struct.Struct("<" + "d"*(dims+scores))
        a, b = (p.joinpath(name).read_bytes() for p in (left, right))
        count = int(n)*67//10
        check(len(a) == len(b) == record.size*count, name)
        row = dict(case=case, n=n, seed=seed, calls=count)
        for label, lo, hi in (("x", 0, dims), ("score", dims, dims+scores)):
            differences = 0
            maximum = 0
            first = ""
            for i in range(count):
                pos = i*record.size
                if a[pos+8*lo:pos+8*hi] != b[pos+8*lo:pos+8*hi]:
                    differences += 1
                    first = first or i+1
                    x, y = record.unpack_from(a, pos), record.unpack_from(b, pos)
                    maximum = max(maximum, *(abs(x[j]-y[j]) for j in range(lo, hi)))
            row.update({label+"_different": differences, label+"_first": first, label+"_max_abs": maximum})
        rows.append(row)
    write(out, rows)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("action", choices=["capture", "compare"])
    parser.add_argument("paths", nargs=3, type=Path)
    args = parser.parse_args()
    (capture if args.action == "capture" else compare)(*args.paths)
