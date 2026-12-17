"""Run existing baseline probes against the study or production library."""
import argparse
import hashlib
import os
from pathlib import Path
import shutil
import subprocess
import tempfile


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("target", choices=["msvc-x86", "msvc-x64", "mingw-x64", "cmake"])
    parser.add_argument("clients", type=Path, help="build directory from baseline/capture.py")
    parser.add_argument("build", type=Path, help="standalone sort study build directory")
    parser.add_argument("--production", action="store_true", help="use a normal CMake build directory")
    args = parser.parse_args()
    expected = {}
    manifest = Path(__file__).resolve().parents[1] / "baseline/expected.tsv"
    for line in manifest.read_text().splitlines():
        targets, key, value = line.split("\t")
        if args.target in targets.split(","):
            expected[key] = value

    def check(key, data):
        if hashlib.sha256(data.encode()).hexdigest() != expected.pop(key):
            raise ValueError("Mismatch: " + key)

    library = args.build.resolve() if args.production else args.build.resolve() / "library"
    env = os.environ.copy()
    with tempfile.TemporaryDirectory() as work:
        if os.name == "nt":
            shutil.copy(library / "gaul.dll", work)
        else:
            env["LD_LIBRARY_PATH"] = str(library)
        for name in ("sort", "trace", "onemax_mt19937"):
            binary = shutil.copy(args.clients / (name + (".exe" if os.name == "nt" else "")), work)
            if os.name != "nt":
                deps = subprocess.check_output(["ldd", binary], text=True, env=env)
                if f"=> {library}/libgaul.so" not in deps:
                    raise RuntimeError("Unexpected libgaul dependency")
            output = subprocess.check_output([binary], text=True, env=env, cwd=work, timeout=90)
            if name != "sort":
                check(name + ".txt", output)
                continue
            changed = 0
            for line in output.splitlines():
                mode, n, keep, levels, duplicates, calls, ids = line.split(" ", 6)
                key = f"{mode}/{n}/{keep}/{levels}"
                check(key, ids)
                if duplicates != expected.pop(key + "/duplicates"):
                    raise ValueError("Changed input for " + key)
                changed += calls != expected.pop(key + "/calls")
            if any("/" in key for key in expected):
                raise ValueError("Missing rank cases")
            if args.production and changed:
                raise ValueError("Custom rank call count changed")
            if not args.production and not changed:
                raise ValueError("Study candidate did not change rank call counts")
    print(args.target, "rank arrays and both OneMax trajectories match")


if __name__ == "__main__":
    main()
