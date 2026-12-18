"""Check a release-1852-v1 replay and independently score Royal Road."""
from collections import Counter
import csv
import hashlib
from pathlib import Path
import sys

# Full uncompressed trace from benchmark-0.1852-0-c449550.zip.
TRACE = "39d3336427f29c368427290dad0deff2da40350b78de74a1f1bada2acd1cd206"


def royal_road(bits):
    if len(bits) != 240 or set(bits) - {"0", "1"}:
        raise ValueError("Invalid historical genome")
    # Work in hundredths. Each eight-bit schema skips seven gap bits.
    ones = [bits[i:i+8].count("1") for i in range(0, 240, 15)]
    total = sum([0, 2, 4, 6, 8, -2, -4, -6, 0][k] for k in ones)
    for width in (1, 2, 4, 8, 16):
        complete = sum(all(k == 8 for k in ones[i:i+width])
                       for i in range(0, 16, width))
        if complete:
            total += 100 + 30 * (complete - 1)
    return total / 100


def main(path):
    if hashlib.sha256(path.read_bytes()).hexdigest() != TRACE:
        raise SystemExit("Release trace mismatch")
    counts = Counter()
    with path.open(encoding="utf-8") as f:
        for row in csv.DictReader(f):
            name = row["configuration"]
            if name.startswith("royalroad"):
                if abs(royal_road(row["genome"]) - float(row["best"])) > 1e-12:
                    raise ValueError(row)
                counts[name] += 1
    print(dict(counts))


if __name__ == "__main__":
    main(Path(sys.argv[1]))
