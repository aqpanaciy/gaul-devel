"""Observe both S-Lang trajectories in an isolated copy of the release sources."""
import argparse
from pathlib import Path
import shutil
import subprocess

from capture import digest, run, write

HOOK = r"""
static boolean observe(int generation, population *pop)
{
  fprintf(stderr, "%d %.17g\n", generation, ga_get_entity_from_rank(pop, 0)->fitness);
  return TRUE;
}

"""


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("out", type=Path)
    parser.add_argument("--sort-study", action="store_true",
                        help="use the isolated sort experiment (GAUL_SORT_STUDY=qsort, merge, tim or intro)")
    args = parser.parse_args()
    out = args.out.resolve()
    out.mkdir(parents=True)
    src, build = out / "source", out / "build"
    shutil.copytree(args.source, src, ignore=shutil.ignore_patterns("build", ".git"))
    test = src / "tests/test_slang.c"
    data = test.read_text().replace("int test_slang_genesis(", HOOK + "int test_slang_genesis(")
    write(test, data.replace("NULL, NULL, NULL, NULL, struggle_score",
                             "observe, NULL, NULL, NULL, struggle_score"))
    project = src / "tests/sort" if args.sort_study else src
    programs = build / "library" if args.sort_study else build
    run("cmake", "-S", project, "-B", build, "-G", "Ninja", "-DCMAKE_BUILD_TYPE=Release",
        "-DGAUL_SLANG=ON")
    run("cmake", "--build", build, "--target", "test_slang", "-j", "5")
    for mode, flags, reference in [("current", [], "test_slang_fisher_yates.log"),
                                   ("legacy", ["--legacy-sus"], "test_slang.log")]:
        expected = (src / "tests/testout" / reference).read_text()
        path = out / (mode + ".txt")
        for attempt in range(2):
            proc = subprocess.run([programs / "test_slang", *flags, "--script", "test_slang.sl"],
                                  cwd=src / "tests", text=True, capture_output=True,
                                  timeout=180, check=True)
            if proc.stdout != expected:
                raise ValueError("S-Lang output differs from " + reference)
            if [int(s.split()[0]) for s in proc.stderr.splitlines()] != list(range(2001)):
                raise ValueError("Incomplete trajectory " + mode)
            if attempt and proc.stderr != path.read_text():
                raise ValueError("Unstable trajectory " + mode)
            write(path, proc.stderr)
        print(digest(path), path.name)


if __name__ == "__main__":
    main()
