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
    parser.add_argument("--release-1852", action="store_true",
                        help="require the 0.1851-0 consumer to detect a 0.1852-0 library")
    args = parser.parse_args()
    if args.reference.samefile(args.candidate):
        parser.error("Use separate reference and candidate installations")
    work = args.out.resolve()
    work.mkdir(parents=True)
    suffix = ".exe" if os.name == "nt" else ""
    clients = ["consumer", "consumer_cpp", "prng_baseline", "mt19937_snapshot", "records"]
    traces = {}
    if args.release_1852:
        for name in ("trace", "onemax_mt19937"):
            clients.append(name)
            traces[name] = (args.clients.parent / (name + ".txt")).read_bytes()
    for name in clients:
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
            for exe in clients:
                deps = subprocess.check_output(["ldd", work / exe], env=env, text=True)
                linked = [line.split("=>")[1].split(" (")[0].strip()
                          for line in deps.splitlines() if line.strip().startswith(
                              ("libgaul.", "libgaul_util.", "libnn_util."))]
                if not linked or any(Path(p).parent != prefix / "lib" for p in linked):
                    raise SystemExit("Unexpected GAUL dependency for " + exe)
        if args.release_1852:
            runtime = b"0.1852-0" if index else b"0.1851-0"
            if run("records", "version").split() != [b"0.1851-0", runtime]:
                raise SystemExit("Unexpected header or runtime version")
        if not index:
            original = run("consumer")
        elif args.release_1852:
            # main.c prints after checking both PRNGs, then requires exact
            # version equality. Require the precise rejection and output.
            try:
                run("consumer")
            except subprocess.CalledProcessError as error:
                if (error.returncode != 1 or error.output != original or
                        not original.startswith(b"GAUL 0.1851-0, pointer ")):
                    raise
                print("Confirmed the original C client's exact-version guard")
            else:
                raise SystemExit("Old consumer did not detect the minor version change")
        else:
            run("consumer")
        for name, expected in traces.items():
            if run(name).replace(b"\r\n", b"\n") != expected:
                raise SystemExit("Changed OneMax trajectory for " + name)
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
