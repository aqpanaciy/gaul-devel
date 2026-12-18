"""Check the full 0.1852-0 series against the 8.1 pilot after verifying both archives."""
import argparse
import json
from pathlib import Path

from summary import require, validate


def compare_release(pilot, candidate):
    here = Path(__file__).resolve().parent
    original = json.loads((here / "config.json").read_bytes())
    release = json.loads((here / "release-1852.json").read_bytes())
    require(json.loads((pilot / "config.json").read_bytes()) == original, "pilot configuration")
    manifest = json.loads((candidate / "manifest.json").read_bytes())
    expected = json.loads((here / "sources.json").read_bytes())
    expected.update(release["sha256"])
    require(manifest["sha256"] == expected, "release inputs")
    previous, old_points = validate(pilot)
    current, points = validate(candidate)
    changed = {"polynomial_ga", "polynomial_moga", "polynomial_sa"}
    original.update(profile=release["profile"], source=release["source"])
    for name in changed:
        original["configurations"][name].update(bounds=[0, 2], repair="periodic",
                                                seed_callback="ga_seed_double_random")
    require(json.loads((candidate / "config.json").read_bytes()) == original, "release configuration")
    planned = {(name, str(seed)) for name in original["configurations"] for seed in original["seeds"]}
    require(current.keys() == planned, "full release series required")
    require(previous.keys() == planned | {(name+"_range", str(seed))
            for name in changed for seed in original["seeds"]}, "full pilot required")
    fixed = 0
    for key, row in current.items():
        prior = previous[key]
        if key[0] in changed:
            require(prior["status"] == "nonfinite" and row["nonfinite"] == "0", ("repair", key))
            require(row["evaluations"] == prior["evaluations"], ("budget", key))
            fixed += 1
        else:
            require(old_points[key] == points[key], ("trajectory", key))
            require(row.keys() == prior.keys() and all(row[k] == prior[k] for k in row
                                                       if k != "seconds"), ("run", key))
    print(len(current)-fixed, "unchanged trials,", fixed, "corrected trials")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("pilot", type=Path)
    parser.add_argument("candidate", type=Path)
    args = parser.parse_args()
    compare_release(args.pilot, args.candidate)
