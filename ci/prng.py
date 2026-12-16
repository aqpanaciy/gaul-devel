"""Collect paired PRNG measurements and check cross-platform GAUR snapshots."""
import argparse
import csv
import hashlib
import math
import os
from pathlib import Path
import shutil
from statistics import median
import struct
import subprocess
import zlib


PLATFORMS = ("x86", "x64", "mingw", "gcc")
GENERATORS = ("GAUL", "MT19937")
LIMITS = {"low_chi2": (160, 370), "high_chi2": (160, 370),
          "lag1": (-0.02, 0.02), "odd": (0.49, 0.51), "xor_match": (0.49, 0.51)}


def measurements(path):
    with path.open(encoding="ascii", newline="") as file:
        rows = list(csv.DictReader(file))
    expected = {(g, n) for g in GENERATORS for n in range(30)}
    if len(rows) != len(expected) or {(r["generator"], int(r["seed"])) for r in rows} != expected:
        raise ValueError("Expected one result per generator and seed 0..29")
    for r in rows:
        bits = r["low_bits"]
        if len(bits) != 256 or set(bits) - set("01"):
            raise ValueError("Invalid low-bit sequence")
        for key in (*LIMITS, "onemax", "sphere", "onemax_us", "sphere_us"):
            r[key] = float(r[key])
            if not math.isfinite(r[key]):
                raise ValueError(f"Non-finite {key}")
        if not (r["onemax_evals"] == r["sphere_evals"] == "256"
                and r["onemax_us"] >= 0 and r["sphere_us"] >= 0
                and 0 <= r["onemax"] <= 64 and r["onemax"].is_integer()
                and 0 <= r["sphere"] <= 8 and -1 <= r["lag1"] <= 1
                and 0 <= r["odd"] <= 1 and 0 <= r["xor_match"] <= 1
                and min(r["low_chi2"], r["high_chi2"]) >= 0):
            raise ValueError(f"Invalid measurement for {r['generator']} seed {r['seed']}")

    return rows


def summary(path):
    rows = measurements(path)
    lines = ["## PRNG pilot", "", "30 seeds, 256 evaluations per task. Flags are diagnostic.", ""]
    for g in GENERATORS:
        group = [r for r in rows if r["generator"] == g]
        unique = len({r["low_bits"] for r in group})
        # OneMax resets the same stream and draws 64 bits with bound 2.
        starts = [r["low_bits"][:64] for r in group]
        lines += [f"### {g}", "", f"Distinct low-bit sequences: {unique}/30"
                  + (" (repeats)" if unique < 30 else ""), "",
                  f"Distinct OneMax starts: {len(set(starts))}/30",
                  f"Median initial ones: {median(s.count('1') for s in starts):g}", "",
                  "| Metric | Min | Median | Max | Flags / 30 |",
                  "|---|---:|---:|---:|---:|"]
        for metric in (*LIMITS, "onemax", "sphere", "onemax_us", "sphere_us"):
            data = [r[metric] for r in group]
            flags = "-"
            if metric in LIMITS:
                lo, hi = LIMITS[metric]
                flags = str(sum(not lo <= x <= hi for x in data))
            lines.append(f"| {metric} | {min(data):.7g} | {median(data):.7g} | {max(data):.7g} | {flags} |")
        lines += ["", f"OneMax successes: {sum(r['onemax'] == 64 for r in group)}/30. "
                  f"Sphere successes: {sum(r['sphere'] <= 0.01 for r in group)}/30.", ""]
    return "\n".join(lines)


def check_file(path):
    data = path.read_bytes()
    if len(data) != 5 * 2512:
        raise ValueError(f"Invalid snapshot file size: {path}")
    for i, position in enumerate((0, 623, 624, 625, 100000)):
        record = data[i * 2512:(i + 1) * 2512]
        if (struct.unpack_from("<4sHHI", record) != (b"GAUR", 1, 1, position % 624 or 624)
                or zlib.crc32(record[:-4]) != int.from_bytes(record[-4:], "little")):
            raise ValueError(f"Invalid header or CRC: {path}, position {position}")
    return data


def collect(build, out):
    client = build / "client"
    out.mkdir(parents=True, exist_ok=True)
    check_file(client / "streams.bin")
    shutil.copyfile(client / "streams.bin", out / "streams.bin")
    if os.name == "nt":
        shutil.copyfile(client / "gaul.dll", out / "gaul.dll")
        suffix = ".exe"
    else:
        shutil.copyfile(build / "prefix/lib/libgaul.so.0", out / "libgaul.so.0")
        suffix = ""
    reader = "mt19937_snapshot" + suffix
    shutil.copyfile(client / reader, out / reader)
    with (out / "pilot.csv").open("wb") as file:
        subprocess.run([client / ("prng_pilot" + suffix)], stdout=file, timeout=60, check=True)
    report = summary(out / "pilot.csv")
    print(report)
    (out / "summary.md").write_text(report, encoding="utf-8")
    if os.getenv("GITHUB_STEP_SUMMARY"):
        with open(os.environ["GITHUB_STEP_SUMMARY"], "a", encoding="utf-8") as file:
            file.write(report + "\n")


def exchange(folder, platform):
    bundles = {p: folder / ("streams-" + p) for p in PLATFORMS}
    home = bundles[platform].resolve()
    reader = home / ("mt19937_snapshot.exe" if os.name == "nt" else "mt19937_snapshot")
    env = os.environ.copy()
    if os.name != "nt":
        reader.chmod(0o755)
        env["LD_LIBRARY_PATH"] = str(home)
    local = check_file(home / "streams.bin")
    print(platform, hashlib.sha256(local).hexdigest())
    for peer, bundle in bundles.items():
        if peer == platform:
            continue
        path = (bundle / "streams.bin").resolve()
        if check_file(path) != local:
            raise ValueError(f"Different snapshot bytes from {peer} and {platform}")
        subprocess.run([reader, "read", path], env=env, timeout=30, check=True)
        print(f"{peer} -> {platform}: 5 snapshots, 1000 words each")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(required=True, dest="command")
    writer = commands.add_parser("collect")
    writer.add_argument("build", type=Path)
    writer.add_argument("out", type=Path)
    reader = commands.add_parser("exchange")
    reader.add_argument("folder", type=Path)
    reader.add_argument("platform", choices=PLATFORMS)
    args = parser.parse_args()
    if args.command == "collect":
        collect(args.build, args.out)
    else:
        exchange(args.folder, args.platform)
