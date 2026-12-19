"""Audit published benchmark controls and regenerate both 0.1853 reports."""
import argparse
import csv
import gzip
import json
from pathlib import Path
import tarfile
import tempfile

from compact import inventory, load, require
from portability import check_status
from report import report
from run import MATRIX, digest, file_hash
from series import name, plan, schedule, trial

BASE = MATRIX.parent


def checksums():
    count = 0
    for listing in sorted(BASE.parent.rglob("*SHA256SUMS")):
        for line in listing.read_text(encoding="ascii").splitlines():
            expected, filename = line.split(None, 1)
            path = listing.parent/filename
            if listing == BASE/"zdt/SHA256SUMS":
                # These three controls identify decompressed reference fronts.
                actual = digest(gzip.decompress(path.with_suffix(".csv.gz").read_bytes()))
            else:
                actual = file_hash(path)
            require(actual == expected, f"checksum mismatch: {path}")
            count += 1
    print(f"{count} checked files")


def replay(source, saved, out):
    report(source, out)
    require(inventory(out) == inventory(saved), f"report differs: {out}")
    print(f"Reproduced {saved}")


def serial(worker, raw, work):
    """Recheck the first Research seed without a concurrent trial scheduler."""
    def checkpoints(path):
        with path.open(newline="", encoding="utf-8") as stream:
            data = list(csv.DictReader(stream))
        for row in data:
            # Peak process memory depends on OS allocation and page residency.
            require(int(row.pop("peak_bytes")) >= 0, path)
        return data

    grid = plan("research")
    grid["seeds"] = grid["seeds"][:1]
    traces = fronts = 0
    for key in schedule(grid):
        source = raw/name(key)
        out = work/name(key)
        result = trial(worker, key, grid["budget"], out)
        require(result.returncode in (0, 1), f"cannot replay {source}")
        if key[0].startswith("zdt"):
            require(checkpoints(source/"trace.csv") == checkpoints(out/"trace.csv"), source)
            require(file_hash(source/"front.csv") == file_hash(out/"front.csv"), source)
            fronts += 1
        else:
            require(file_hash(source/"trace.csv") == file_hash(out/"trace.csv"), source)
        traces += 1
    print(f"Matched {traces} serial traces and {fronts} front files")


def research(work):
    bundle = BASE/"acceptance"
    source = work/"input"
    source.mkdir()
    with tarfile.open(bundle/"input.tar.gz", "r:gz") as archive:
        for filename in ("manifest.json", "runs.csv", "SHA256SUMS"):
            member = archive.getmember("input/"+filename)
            require(member.isfile(), filename)
            (source/filename).write_bytes(archive.extractfile(member).read())
    meta, rows = load(source)
    require(meta["plan"]["profile"] == "research" and "concurrency" in meta, "wrong series")
    audit = json.loads((bundle/"portability.json").read_bytes())
    require(audit["environment"] == meta["environment"] and audit["trials"] == len(rows),
            "inconsistent audit")
    stops = []
    for row in rows:
        key = row["task"], row["instance"], row["method"], row["seed"]
        check_status(row, key, "research")
        if row["status"] != "budget":
            stops.append(name(key))
    require(stops == audit["resource_stops"], "inconsistent resource ledger")
    print(f"{len(rows)} Research trials, {len(stops)} resource stops")
    replay(source, bundle/"output", work/"research")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--archive", type=Path, help="also check the external trials.tar.gz")
    parser.add_argument("--serial", nargs=2, type=Path, metavar=("WORKER", "RAW"),
                        help="also replay the first seed with the original build and raw tree")
    args = parser.parse_args()
    checksums()
    if args.archive:
        expected = (BASE/"acceptance/trials.sha256").read_text().split()[0]
        require(file_hash(args.archive) == expected, "wrong raw archive")
    with tempfile.TemporaryDirectory() as temp:
        work = Path(temp)
        replay(BASE/"statistics/input", BASE/"statistics/output", work/"pilot")
        research(work)
        if args.serial:
            serial(*args.serial, work)
