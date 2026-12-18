"""Independent front, geometry and worker checks for ZDT v1."""
import csv
import hashlib
import json
import math
from pathlib import Path
import random
import subprocess
import sys
import tempfile
import unittest

from indicators import front, nearest, quality, reference, spread

CLI = Path(__file__).resolve().parents[1] / "run.py"
WORKER = sys.argv[1]


def rows(path):
    with path.open(newline="", encoding="utf-8") as f:
        return list(csv.DictReader(f))


class Indicators(unittest.TestCase):
    def test_reference(self):
        for task, count in zip(("zdt1", "zdt2", "zdt3"), (100001, 100001, 26574)):
            _, parts = reference(task)
            points = [p for part in parts for p in part]
            self.assertEqual(len(points), count)
            self.assertEqual(list(front(points)), points)
            if task == "zdt3":
                self.assertEqual([(a[0][0], a[-1][0]) for a in parts],
                                 [(0, .083), (.18223, .25776), (.40932, .45388),
                                  (.6184, .65251), (.82334, .85183)])
                self.assertLess(points[-1][1], 0)
                self.assertEqual(quality(parts[2], parts)["covered"], 1)
            else:
                self.assertEqual(points[25000], (.25, .5 if task == "zdt1" else .9375))
            exact = quality(points, parts)
            self.assertEqual((exact["gd"], exact["igd"], exact["covered"]), (0, 0, len(parts)))

    def test_small(self):
        ref = [[(0, 1), (.5, .5), (1, 0)]]
        empty = quality([], ref)
        self.assertEqual((empty["hv"], empty["gd"], empty["igd"], empty["spread"]),
                         (0, None, None, None))
        single = quality([(.1, .1)], ref)
        self.assertAlmostEqual(single["hv"], 1)
        self.assertIsNone(single["spread"])
        a, b = (.1, .6), (.6, .1)
        points = front([b, a, a, (.2, .7), (.1, .8), (.7, .1), (2, 0)])
        self.assertEqual(points, {a: 2, b: 1, (2, 0): 1})
        self.assertAlmostEqual(quality(points, ref)["hv"], .75)
        half = quality(ref[0][:2], ref)
        self.assertEqual(half["gd"], 0)
        self.assertAlmostEqual(half["igd"], math.sqrt(.5)/3)
        self.assertAlmostEqual(half["spread"], .5)
        shifted = quality([(0, 1.1), (.5, .6), (1, .1)], ref)
        self.assertAlmostEqual(shifted["igd"], .1)
        self.assertAlmostEqual(shifted["gd"], .1)
        self.assertEqual(quality(ref[0], ref)["spread"], 0)
        self.assertIsNone(spread([(1, 1)]*2, [(1, 1)]*2))
        self.assertEqual(list(nearest([(.5, .5)], [(0, 1), (1, 0)]))[0][1], 0)
        split = quality([(0, 1), (.5, .5), (1, 0)], [[(0, 1)], [(1, 0)]])
        self.assertIsNotNone(split["spread_1"])
        self.assertIsNone(split["spread_2"])
        self.assertIsNone(split["spread"])

    def test_brute_force(self):
        rng = random.Random(185300)
        def curve(n):
            return list(zip(sorted(rng.random() for _ in range(n)),
                            sorted((rng.random() for _ in range(n)), reverse=True)))
        for n in range(1, 40):
            a, b = curve(n), curve(40-n)
            for p, (d, index) in zip(a, nearest(a, b)):
                expected, j = min((math.dist(p, q), j) for j, q in enumerate(b))
                self.assertAlmostEqual(d, expected)
                self.assertEqual(index, j)


class Runner(unittest.TestCase):
    def invoke(self, out, task, mode, budget, *extra):
        cmd = [sys.executable, "-B", str(CLI), "--worker", WORKER, "--task", task,
               "--algorithm", "moga", "--dimension", "30", "--seed", "185300",
               "--survival", mode, "--budget", str(budget), "--out", str(out), *extra]
        return subprocess.run(cmd, capture_output=True, timeout=60)

    def test_smoke(self):
        with tempfile.TemporaryDirectory() as root:
            initial = set()
            for task in ("zdt1", "zdt2", "zdt3"):
                sha, _ = reference(task)
                for mode in ("best_set", "pareto_set"):
                    out = Path(root) / (task + mode)
                    result = self.invoke(out, task, mode, 1000)
                    self.assertEqual(result.returncode, 0, result.stderr)
                    run, = rows(out / "runs.csv")
                    self.assertEqual((run["calls"], run["status"], run["first_hit"]), ("1000", "budget", ""))
                    trace = rows(out / "trace.csv")
                    initial.update(r["population_sha256"] for r in trace if r["event"] == "initial")
                    self.assertEqual([r["calls"] for r in trace if r["event"] == "checkpoint"],
                                     ["1", "100", "1000"])
                    self.assertEqual(run["survivor_calls"], "860")
                    data = rows(out / "front.csv")
                    self.assertTrue(all(r["reference_sha256"] == sha for r in data))
                    for metric in rows(out / "summary.csv"):
                        members = [r for r in data if (r["kind"], r["calls"]) ==
                                   (metric["kind"], metric["calls"])]
                        self.assertEqual(sum(int(r["multiplicity"]) for r in members),
                                         int(metric["nondominated"]))
                        pairs = [(float(r["f1"]), float(r["f2"])) for r in members]
                        self.assertEqual(list(front(pairs)), pairs)
                        self.assertEqual(len(pairs), int(metric["unique"]))
                    for line in (out / "SHA256SUMS").read_text().splitlines():
                        expected, name = line.split("  ")
                        self.assertEqual(hashlib.sha256((out / name).read_bytes()).hexdigest(), expected)
                    config = json.loads((out / "manifest.json").read_bytes())["configuration"]
                    self.assertEqual(config["survival"], mode)
            self.assertEqual(len(initial), 1)

    def test_bounded(self):
        with tempfile.TemporaryDirectory() as root:
            initial = set()
            for mode in ("maximin", "fronts", "nsga2_190", "nsga2"):
                out = Path(root) / mode
                result = self.invoke(out, "zdt3", mode, 1001)
                self.assertEqual(result.returncode, 0, result.stderr)
                run, = rows(out / "runs.csv")
                trace = rows(out / "trace.csv")
                initial.update(r["population_sha256"] for r in trace if r["event"] == "initial")
                batch = 100 if mode == "nsga2" else 190
                self.assertEqual(int(run["peak_size"]), 100 + batch)
                self.assertEqual(run["calls"], "1001")
                self.assertEqual(int(run["survivor_calls"]), 100 + (901 // batch) * batch)
                self.assertEqual([int(r["calls"]) for r in trace if r["event"] == "generation"],
                                 list(range(100, 1002, batch)))
                self.assertTrue(all(r["size"] == "100" for r in trace if r["event"] == "generation"))
                self.assertEqual(run["status"], "budget")
            self.assertEqual(len(initial), 1)

    def test_fixed_mutation(self):
        with tempfile.TemporaryDirectory() as root:
            initial = set()
            for batch in (100, 180):
                for family in ("maximin", "nsga2", "hybrid", "hybrid_rank"):
                    mode = "nsga2" if (batch, family) == (100, "nsga2") else f"{family}_{batch}"
                    out = Path(root) / mode
                    result = self.invoke(out, "zdt3", mode, 1000)
                    self.assertEqual(result.returncode, 0, result.stderr)
                    run, = rows(out / "runs.csv")
                    self.assertEqual((run["mutation_children"], run["crossover_children"]), ("90", "810"))
                    self.assertEqual(int(run["generation"]), 900 // batch)
                    self.assertEqual(run["survivor_calls"], "1000")
                    self.assertEqual(int(run["peak_size"]), 100 + batch)
                    self.assertEqual(run["size"], "100")
                    initial.update(r["population_sha256"] for r in rows(out / "trace.csv")
                                   if r["event"] == "initial")
            self.assertEqual(len(initial), 1)

    def test_prefix_and_invalid(self):
        with tempfile.TemporaryDirectory() as root:
            for n in (0, 1, 99, 100):
                out = Path(root) / str(n)
                result = self.invoke(out, "zdt3", "pareto_set", n)
                self.assertEqual(result.returncode, 0, result.stderr)
                run, = rows(out / "runs.csv")
                self.assertEqual(int(run["calls"]), n)
                self.assertEqual(run["generation"], "0" if n == 100 else "")
                self.assertEqual(int(run["size"]), 100 if n == 100 else 0)
            for flag, value in [("--dimension", "20"), ("--algorithm", "ga"),
                                ("--prng", "mt19937"), ("--stop", "target"),
                                ("--survival", "parents_die"), ("--task", "sphere")]:
                out = Path(root) / "invalid"
                self.assertNotEqual(self.invoke(out, "zdt1", "best_set", 10, flag, value).returncode, 0)
                self.assertFalse(out.exists())


if __name__ == "__main__":
    unittest.main(argv=[sys.argv[0]])
