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


def check_mitchell(rows):
    if (rows[:4] != ["A 00000110 2", "B 11101110 6", "C 00100000 1", "D 00110100 3"]
            or not 6 <= len(rows) <= 105 or rows[4] != "generation=0 best=11101110 fitness=6"):
        return False
    for generation, row in enumerate(rows[4:]):
        match = re.fullmatch(rf"generation={generation} best=([01]{{8}}) fitness=([0-8])", row)
        if not match or match[1].count("1") != int(match[2]):
            return False
        if int(match[2]) == 8 or generation == 100:
            return generation == len(rows)-5
    return False


def dejong_loss(i, x):
    if i == 1:
        return sum(v*v for v in x)
    if i == 2:
        return (1-x[0])**2 + 100*(x[1]-x[0]**2)**2
    if i == 3:
        return sum(math.floor(v) for v in x)
    if i == 4:
        return sum(k*v**4 for k, v in enumerate(x, 1))
    grid = range(-32, 33, 16)
    holes = ((a, b) for b in grid for a in grid)
    return 1/(0.002 + sum(1/(j+(x[0]-a)**6+(x[1]-b)**6)
                         for j, (a, b) in enumerate(holes, 1)))


def check_dejong(rows):
    if len(rows) != 11:
        return False
    for i, expected in enumerate((14, 104, -2, 1.125, 0.9980038388186492), 1):
        m = re.fullmatch(rf"F{i} check=({NUMBER})", rows[i-1])
        if not m or not math.isclose(float(m[1]), expected, rel_tol=1e-13):
            return False
    # Box-Muller on the first three uniform pairs from MT19937 seed 5489.
    noise = (1.5238436000629154, 0.44585498271732377, 1.1572072939140188)
    m = re.fullmatch("F4 noise" + rf" ({NUMBER})"*3, rows[5])
    if not m or not all(math.isclose(float(a), b, rel_tol=1e-13) for a, b in zip(m.groups(), noise)):
        return False
    for i, (n, bound) in enumerate(((3, 5.12), (2, 2.048), (5, 5.12), (30, 1.28), (2, 65.536)), 1):
        m = re.fullmatch(rf"F{i} observed=({NUMBER}) loss=({NUMBER}) x=({NUMBER}(?:,{NUMBER})*)",
                         rows[5+i])
        if not m:
            return False
        observed, loss = float(m[1]), float(m[2])
        x = list(map(float, m[3].split(",")))
        if (len(x) != n or not all(abs(v) <= bound for v in x)
                or not math.isfinite(observed) or (observed == loss) != (i != 4)
                or not math.isclose(loss, dejong_loss(i, x), rel_tol=1e-12, abs_tol=1e-14)):
            return False
    return True


def check(name, output, folder):
    if name == "tree_expression":
        def evaluate(tokens, x, depth=0):
            if depth > 4:
                raise ValueError
            op = next(tokens)
            if op in "x1":
                return x if op == "x" else 1
            a = evaluate(tokens, x, depth + 1)
            b = evaluate(tokens, x, depth + 1)
            return {"+": a+b, "-": a-b, "*": a*b}[op]

        last = math.inf
        for g, line in enumerate(output.splitlines()):
            row = re.fullmatch(r"generation=(\d+) expression=([x1+*-]{1,15}) error=(\d+)", line)
            if not row or int(row[1]) != g or g > 200 or last == 0:
                return False
            error = 0
            for x in range(-3, 4):
                tokens = iter(row[2])
                try:
                    error += abs(evaluate(tokens, x) - (x*x+x))
                except (StopIteration, ValueError):
                    return False
                if next(tokens, None) is not None:
                    return False
            if int(row[3]) != error or error > last or (g == 0 and not error):
                return False
            last = error
        return last == 0
    if name == "list_sequence":
        target = "GAULGAUL"
        last = -100
        for g, line in enumerate(output.splitlines()):
            row = re.fullmatch(r"generation=(\d+) best=([GAUL]{0,12}) fitness=(-?\d+)", line)
            if not row or int(row[1]) != g or g > 200 or last == len(target):
                return False
            word = row[2]
            score = sum(a == b for a, b in zip(word, target)) - abs(len(word) - len(target))
            if int(row[3]) != score or score < last:
                return False
            last = score
        return last == len(target)
    if name == "mitchell":
        return check_mitchell(output.splitlines())
    if name == "dejong":
        return check_dejong(output.splitlines())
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
        repeat = name in ("tree_expression", "list_sequence", "mitchell", "dejong", "onemax_mt19937", "pso_sphere", "pso_fit", "pso_hybrid")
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
