"""Summarize Massif samples from the separate seed-zero memory study."""
import argparse
import csv
import re
from pathlib import Path

from compare import METHODS, require


def samples(folder):
    for function in ("sphere", "rosenbrock"):
        for dim in (2, 5, 10, 20):
            for method in METHODS:
                path = folder / f"{function}-{dim}-{method}"
                text = path.read_text(encoding="utf-8")
                require("--stacks=yes" in text and f"{method} {function} {dim} 0\n" in text,
                        f"unexpected Massif command in {path}")
                blocks = re.findall(r"mem_heap_B=(\d+)\nmem_heap_extra_B=(\d+)\nmem_stacks_B=(\d+)",
                                    text)
                require(blocks, f"missing samples in {path}")
                peak = max(sum(map(int, sample)) for sample in blocks)
                yield function, dim, method, 0, peak


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    rows = list(samples(args.folder))
    with args.output.open("x", encoding="ascii", newline="") as stream:
        writer = csv.writer(stream, lineterminator="\n")
        writer.writerow(["function", "dim", "method", "seed", "peak_bytes"])
        writer.writerows(rows)
