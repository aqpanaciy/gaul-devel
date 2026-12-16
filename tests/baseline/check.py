"""Compare a captured directory to the named 0.1851-0 baseline."""
import argparse
import hashlib
from pathlib import Path


def sha(data):
    return hashlib.sha256(data).hexdigest()


def fingerprints(folder):
    result = {}
    for path in sorted(folder.glob("*.txt")):
        if path.name == "sort.txt":
            # Preserve the ID contract separately from the cost of the old algorithm.
            for line in path.read_text().splitlines():
                mode, n, keep, levels, duplicates, calls, ids = line.split(" ", 6)
                key = f"{mode}/{n}/{keep}/{levels}"
                if key in result or sorted(map(int, ids.split())) != list(range(int(n))):
                    raise ValueError("Invalid rank permutation " + key)
                result[key] = sha(ids.encode())
                result[key + "/duplicates"] = duplicates
                result[key + "/calls"] = calls
        else:
            result[path.name] = sha(path.read_bytes())
    for name in ("original", "resumed", "verified"):
        path = folder / (name + ".dat")
        if path.exists():
            data = path.read_bytes()
            magic = b"FORMAT: GAUL POPULATION 004"
            if not data.startswith(magic):
                raise ValueError("Invalid format " + name)
            # ga_io.c writes a 64-byte version/build date between the tag and data.
            result[path.name] = sha(data[len(magic) + 64:])
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("target")
    parser.add_argument("folder", type=Path)
    args = parser.parse_args()
    expected = {}
    for line in Path(__file__).with_name("expected.tsv").read_text().splitlines():
        targets, key, value = line.split("\t")
        if args.target in targets.split(","):
            expected[key] = value
    if not expected:
        parser.error("Unknown target " + args.target)
    actual = fingerprints(args.folder)
    failures = 0
    for key in sorted(expected.keys() | actual.keys()):
        if expected.get(key) != actual.get(key):
            print(key, "expected", expected.get(key), "got", actual.get(key))
            failures += 1
    if failures:
        raise SystemExit(1)
    print(args.target, len(expected), "checks passed")


if __name__ == "__main__":
    main()
