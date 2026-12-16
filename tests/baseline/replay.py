"""Exercise old client binaries against two installations of the same ABI."""
import argparse
import os
from pathlib import Path
import shutil
import subprocess


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("clients", "reference", "candidate", "out"):
        parser.add_argument(name, type=Path)
    args = parser.parse_args()
    if args.reference.samefile(args.candidate):
        parser.error("Use separate reference and candidate installations")
    work = args.out.resolve()
    work.mkdir(parents=True)
    suffix = ".exe" if os.name == "nt" else ""
    for name in ("consumer", "consumer_cpp", "prng_baseline", "mt19937_snapshot", "records"):
        shutil.copy(args.clients / (name + suffix), work)

    def run(name, *options):
        return subprocess.check_output([work / (name + suffix), *options],
                                       cwd=work, env=env, timeout=60)

    env = os.environ.copy()
    for index, prefix in enumerate((args.reference.resolve(), args.candidate.resolve())):
        if os.name == "nt":
            shutil.copy(prefix / "bin/gaul.dll", work)
        else:
            env["LD_LIBRARY_PATH"] = str(prefix / "lib")
            for exe in ("consumer", "consumer_cpp", "prng_baseline", "mt19937_snapshot", "records"):
                deps = subprocess.check_output(["ldd", work / exe], env=env, text=True)
                linked = [line.split("=>")[1].split(" (")[0].strip()
                          for line in deps.splitlines() if line.strip().startswith(
                              ("libgaul.", "libgaul_util.", "libnn_util."))]
                if not linked or any(Path(p).parent != prefix / "lib" for p in linked):
                    raise SystemExit("Unexpected GAUL dependency for " + exe)
        run("consumer")
        run("consumer_cpp")
        run("prng_baseline")
        if index == 0:
            next_word = run("records", "write")
            run("mt19937_snapshot", "write", "streams.bin")
        if run("records", "read") != next_word:
            raise SystemExit("Changed random_state continuation")
        run("mt19937_snapshot", "read", "streams.bin")
        print("Replayed", prefix)


if __name__ == "__main__":
    main()
