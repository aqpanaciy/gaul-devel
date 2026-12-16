"""Compare two collected pilot bundles. Only --raw loads native libraries."""
import argparse
import ctypes as c
import hashlib
import os
from pathlib import Path
from statistics import median
import struct

from prng import GENERATORS, check_file, measurements


def samples(folder):
    rows = measurements(folder / "pilot.csv")
    return {(r["generator"], int(r["seed"])): r for r in rows}


def words(folder, generator, seed):
    lib = c.CDLL(str((folder / ("gaul.dll" if os.name == "nt" else "libgaul.so.0")).resolve()))
    if generator == "GAUL":
        lib.random_seed.argtypes = [c.c_uint]
        lib.random_seed.restype = None
        lib.random_rand.restype = c.c_uint
        lib.random_seed(seed)
        return [lib.random_rand() for _ in range(65536)]

    lib.ga_mt19937_create.argtypes = [c.c_uint32]
    lib.ga_mt19937_create.restype = c.c_void_p
    lib.ga_mt19937_next.argtypes = [c.c_void_p, c.POINTER(c.c_uint32)]
    lib.ga_mt19937_destroy.argtypes = [c.c_void_p]
    lib.ga_mt19937_destroy.restype = None
    mt = lib.ga_mt19937_create(seed)
    if not mt:
        raise RuntimeError("Cannot create MT19937")
    try:
        value = c.c_uint32()
        data = []
        for _ in range(65536):
            if not lib.ga_mt19937_next(mt, c.byref(value)):
                raise RuntimeError("MT19937 draw failed")
            data.append(value.value)
        return data
    finally:
        lib.ga_mt19937_destroy(mt)


def compare_words(before, after, generator, rows):
    digest = hashlib.sha256()
    low = []
    for seed in range(30):
        data = words(after, generator, seed)
        if data != words(before, generator, seed):
            raise ValueError(f"{generator} seed {seed}: raw stream changed")
        if "".join(str(x & 1) for x in data[:256]) != rows[generator, seed]["low_bits"]:
            raise ValueError(f"{generator} seed {seed}: library disagrees with pilot")
        digest.update(struct.pack("<65536I", *data))
        low.append(bytes(x & 255 for x in data))
    print("  Raw SHA-256", digest.hexdigest())
    for k in (1, 2, 3, 4, 5, 6, 8):
        mask = bytes(x % (1 << k) for x in range(256))
        print(f"  Distinct low-{k} streams", len({s.translate(mask) for s in low}))
    # The pilot resets before each task. OneMax takes 64 initial words.
    # Sphere takes 16, then a coordinate index and two words per proposal.
    print("  OneMax index schedules", len({bytes(x % 64 for x in s[64:319]) for s in low}))
    print("  Sphere index schedules", len({bytes(x % 8 for x in s[16:781:3]) for s in low}))


def compare(before, after, raw):
    old, new = samples(before), samples(after)
    if check_file(before / "streams.bin") != check_file(after / "streams.bin"):
        raise ValueError("MT19937 snapshot bytes changed")
    for key in old:
        for field in (old[key].keys() | new[key].keys()) - {"onemax_us", "sphere_us"}:
            if old[key][field] != new[key][field]:
                raise ValueError(f"{key}: {field} changed")
    print("All 60 rows match except for timing. Snapshot bytes match.")
    for g in GENERATORS:
        starts = [new[g, i]["low_bits"][:64] for i in range(30)]
        counts = [s.count("1") for s in starts]
        print(g, "distinct starts", len(set(starts)), "initial ones (min/median/max)",
              min(counts), median(counts), max(counts))
        for field in ("onemax_us", "sphere_us"):
            times = [median(rows[g, i][field] for i in range(30)) for rows in (old, new)]
            print(f"  {field} {times[0]:g} -> {times[1]:g}")
        if raw:
            compare_words(before, after, g, new)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("before", type=Path)
    parser.add_argument("after", type=Path)
    parser.add_argument("--raw", action="store_true",
                        help="Load trusted libraries matching the Python process architecture")
    args = parser.parse_args()
    compare(args.before, args.after, args.raw)
