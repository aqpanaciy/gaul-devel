"""Negative checks against a temporary copy of a completed handoff."""
import sys
import shutil
import tempfile
from pathlib import Path

from run import sha, check
from verify import verify


def change(root, file, field):
    path = root / file
    lines = path.read_text().splitlines()
    pos = lines[0].split(",").index(field)
    row = lines[1].split(",")
    row[pos] = "999999"
    lines[1] = ",".join(row)
    path.write_bytes(("\n".join(lines) + "\n").encode())
    # Refresh the checksum to exercise the semantic checks.
    sums = root / "SHA256SUMS"
    files = [line.split()[1] for line in sums.read_text().splitlines()]
    sums.write_bytes("".join(f"{sha(root / f)}  {f}\n" for f in files).encode())


def main(source):
    verify(source)
    for name, field in (("trace.csv", "rng"), ("counters.csv", "calls"),
                        ("counters.csv", "raw_ms"), ("runs.csv", "rest_ms"),
                        ("summary.csv", "median_ms")):
        with tempfile.TemporaryDirectory() as work:
            root = Path(work) / "copy"
            shutil.copytree(source, root)
            change(root, name, field)
            try:
                verify(root)
            except ValueError:
                print("Rejected", name, field)
            else:
                check(False, (name, field))


if __name__ == "__main__":
    main(sys.argv[1])
