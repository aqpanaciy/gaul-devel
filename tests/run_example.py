"""Run one GAUL example in isolation and check its algorithm output."""
import math
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile

PAIRS = b"0 0.1\n0.1 0.2\n0.2 0.3\n0.3 0.4\n0.4 0.5\n0.5 0.6\n"
NUMBER = r"-?\d+(?:\.\d+)?(?:[eE][+-]?\d+)?\b"


def check(name, output, folder):
    if name == "pso_hybrid":
        row = re.fullmatch(rf"initial=({NUMBER}) refined=({NUMBER}) evaluations=1040 sweeps=0", output.strip())
        return row and 0 <= float(row[2]) < float(row[1]) and float(row[2]) < 1e-10
    if name == "pso_sphere":
        row = re.fullmatch(rf"x=({NUMBER}) y=({NUMBER}) loss=({NUMBER}) evaluations=10000", output.strip())
        if not row:
            return False
        x, y, loss = map(float, row.groups())
        return 0 <= loss <= 1e-10 and math.isclose(loss, x*x + y*y)
    if name == "pso_fit":
        row = re.fullmatch(rf"paused=27 score=({NUMBER})\nslope=({NUMBER}) intercept=({NUMBER}) "
                           rf"score=({NUMBER}) evaluations=(\d+) first_hit=(\d+) restarts=(\d+)", output.strip())
        if not row:
            return False
        paused, slope, intercept, score = map(float, row.groups()[:4])
        calls, hit, restarts = map(int, row.groups()[4:])
        error = sum((slope*x + intercept - (2*x - 1))**2 for x in range(-2, 3))
        return (paused < -1e-12 <= score <= 0 and math.isclose(-score, error, abs_tol=1e-20)
                and 40 < calls == hit <= 20000 and restarts <= (calls-21)//2000)
    if name == "onemax_mt19937":
        rows = output.splitlines()
        if len(rows) != 101:
            return False
        for generation, row in enumerate(rows):
            match = re.fullmatch(r"(\d+) (\d+) ([01]{64})", row)
            if not match or int(match[1]) != generation or int(match[2]) != match[3].count("1"):
                return False
        return True
    if name.startswith(("polynomial_", "fitting")):
        return re.search(r"\(fitness = " + NUMBER + r"\)$", output.strip())
    if name.startswith("all5s"):
        return output.strip().endswith("With score = 1.000000")
    if name.startswith("wildfire"):
        return re.search(r"with score -?\d+, was:\s+\d+ cisterns", output)
    if name in ("pingpong", "pingpong9"):
        size = 9 if name == "pingpong9" else 25
        return ("The final solution found was:" in output and
                sorted(map(int, output.splitlines()[-1].split())) == list(range(size)))
    if name.startswith("pingpong_"):
        return re.search(r"Ave\. loss = " + NUMBER + r"\s+wins = \d+", output)
    if name.startswith("royalroad"):
        return re.search(r"^score = " + NUMBER + r" highestlevel = \d+", output, re.M)
    if name in ("mixed", "onemax"):
        return re.search(r"final solution .* had score\s+" + NUMBER, output)
    if name == "nnevolve":
        score = re.search(r"fitness of the final solution found was: (" + NUMBER + ")", output)
        return (score and 0 < float(score[1]) <= 1
                and output.count("Total network error is ") >= 2
                and all((folder / f).stat().st_size for f in ("ga_best.nn", "bp_best.nn")))
    if name == "struggle_systematicsearch":
        return "Wh\nWith score = 7.080000\nThis required 9025 iterations" in output
    if name.startswith("struggle5"):
        return len(re.findall(r"on island \d+ with score " + NUMBER, output)) == 5
    if name in ("struggle2", "struggle3", "struggle4"):
        return len(re.findall(r"with score " + NUMBER, output)) == (3 if name == "struggle2" else 1)
    if name.startswith(("goldberg", "struggle")) or name == "saveload":
        return re.search(r"With score = " + NUMBER, output)
    raise ValueError(f"No check for {name}")


def main(exe):
    name = exe.stem
    launcher = []
    if sys.argv[2:3] == ["--skip"]:
        print(sys.argv[3])
        return 77
    if sys.argv[2:3] == ["--mpi"]:
        launcher = [*sys.argv[3:], "2"]
    elif name.endswith(("_mp", "_mpi")):
        print("MPI disabled or legacy MPI variant outside tested configuration")
        return 77
    if os.name == "nt" and name.endswith(("_threaded", "_forked")):
        print("Requires POSIX threads or fork")
        return 77
    env = dict(os.environ, GAUL_EXAMPLE_SMOKE="1", GA_NUM_THREADS="2", GA_NUM_PROCESSES="2")
    with tempfile.TemporaryDirectory() as work:
        folder = Path(work)
        commands = [["-n", "2", "-o", "first.dat"],
                    ["-n", "1", "-i", "first.dat", "-o", "next.dat"]] if name == "saveload" else [[]]
        previous = None
        repeat = name in ("onemax_mt19937", "pso_sphere", "pso_fit", "pso_hybrid")
        if repeat:
            commands = [[], []]
        for args in commands:
            proc = subprocess.run([*launcher, exe, *args], cwd=work, env=env, timeout=25,
                                  input=PAIRS if name.startswith("fitting") else b"",
                                  stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
            output = proc.stdout.decode("latin1").replace("\r\n", "\n")
            if repeat:
                if previous is not None and output != previous:
                    print(f"{name} output differs between runs")
                    return 1
                previous = output
            if name == "struggle5_forked" and proc.returncode == 77:
                print(output)
                return 77
            if launcher and (sorted(re.findall(r"Rank (\d+) finalized", output)) != ["0", "1"]
                             or not re.search(r"Rank 1 finalized[.] Evaluations: [1-9]", output)):
                print(output[-1500:])
                return 1
            if proc.returncode or not check(name, output, folder):
                print(f"{name} exited with {proc.returncode}\n{output[:1500]}\n{output[-1200:]}")
                return 1
            if args and not (folder / args[-1]).stat().st_size:
                return 1
    return 0


if __name__ == "__main__":
    sys.exit(main(Path(sys.argv[1]).resolve()))
