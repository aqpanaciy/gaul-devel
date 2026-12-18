"""Exercise the CLI and the separately instrumented callback path."""
import csv
import hashlib
import json
import math
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

CLI = Path(__file__).with_name("run.py")
WORKER, AUDIT = sys.argv[1:]


def rows(path):
    with path.open(encoding="utf-8", newline="") as stream:
        return list(csv.DictReader(stream))


class Trial(unittest.TestCase):
    def setUp(self):
        root = tempfile.TemporaryDirectory()
        self.addCleanup(root.cleanup)
        self.root = Path(root.name)

    def invoke(self, name, budget, *extra, worker=WORKER, fail=False, **env):
        out = self.root / name
        command = [sys.executable, "-B", str(CLI), "--worker", worker,
                   "--task", "onemax", "--algorithm", "ga", "--dimension", "32",
                   "--budget", str(budget), "--seed", "185300", "--out", str(out), *extra]
        result = subprocess.run(command, env=dict(os.environ, **env),
                                capture_output=True, timeout=30)
        self.assertEqual(result.returncode != 0, fail, result.stderr)
        return out

    def check_run(self, path):
        sums = (path / "SHA256SUMS").read_text().splitlines()
        self.assertEqual({line.split("  ")[1] for line in sums},
                         {p.name for p in path.iterdir()} - {"SHA256SUMS"})
        for line in sums:
            expected, name = line.split("  ")
            self.assertEqual(hashlib.sha256((path / name).read_bytes()).hexdigest(), expected)
        self.assertEqual(json.loads((path / "manifest.json").read_bytes())["threads"], 1)
        run, = rows(path / "runs.csv")
        return run, rows(path / "trace.csv")

    def test_prefix(self):
        for budget, completed in [(0, []), (1, []), (99, []), (100, ["0"]),
                                  (101, ["0"]), (289, ["0"]), (290, ["0", "1"])]:
            with self.subTest(budget=budget):
                run, trace = self.check_run(self.invoke(str(budget), budget))
                self.assertEqual(int(run["calls"]), budget)
                self.assertEqual(bool(run["best"]), bool(budget))
                self.assertEqual([r["generation"] for r in trace if r["event"] == "generation"],
                                 completed)
                self.assertEqual([int(r["calls"]) for r in trace if r["event"] == "checkpoint"],
                                 sorted(i for i in {1, 100, budget} if 0 < i <= budget))

    def test_replay_and_target(self):
        for rng in ["builtin", "mt19937"]:
            args = ["--prng", rng]
            out = self.invoke(rng, 10000, *args)
            run, trace = self.check_run(out)
            self.assertEqual(run["calls"], "10000")
            self.assertEqual(run["status"], "budget")
            self.assertEqual(run["best"], "32")
            first = next(r for r in trace if r["best"] == "32")
            self.assertEqual(first["calls"], run["first_hit"])
            self.assertLess(int(run["first_hit"]), 10000)
            for worker in (WORKER, AUDIT):
                replay = self.invoke(rng + "-" + Path(worker).stem, 10000, *args, worker=worker)
                self.assertEqual((out / "trace.csv").read_bytes(),
                                 (replay / "trace.csv").read_bytes())
            early, _ = self.check_run(self.invoke(rng + "-early", 10000, *args, "--stop", "target"))
            self.assertEqual(early["calls"], run["first_hit"])
            self.assertEqual(early["status"], "target")
            self.assertNotEqual(run["configuration"], early["configuration"])
        self.assertNotEqual((self.root / "mt19937/trace.csv").read_bytes(),
                            (self.root / "builtin/trace.csv").read_bytes())

    def test_rescore_and_failure(self):
        run, trace = self.check_run(self.invoke("rescore", 200, worker=AUDIT, BENCH_RESCORE="1"))
        self.assertEqual(run["calls"], "200")
        self.assertEqual([r["calls"] for r in trace if r["event"] == "generation"], ["200"])
        self.assertTrue(all(int(r["calls"]) % 2 for r in trace if r["event"] == "improvement"))
        for fault in ("callback", "nonfinite"):
            out = self.invoke(fault, 100, worker=AUDIT, fail=True, BENCH_FAULT=fault)
            run, trace = self.check_run(out)
            self.assertEqual((run["calls"], run["failure"]), ("3", fault))
            self.assertEqual(trace[-1]["event"], fault)
            self.assertEqual(rows(out / "summary.csv")[0]["valid"], "0")

    def test_registered_lengths(self):
        for n in (32, 64, 128, 256):
            for rng in ("builtin", "mt19937"):
                out = self.invoke(f"{rng}-{n}", 291, "--dimension", str(n),
                                  "--seed", "4294967295", "--prng", rng)
                run, trace = self.check_run(out)
                self.assertEqual(int(run["calls"]), 291)
                for row in trace:
                    if row["genome"]:
                        self.assertEqual(len(row["genome"]), n)
                        self.assertEqual(row["genome"].count("1"), int(row["best"]))
                self.assertEqual([r["event"] for r in trace if r["population_sha256"]],
                                 ["initial", "partial"])

    def test_minimum_sizes(self):
        # Complete the 1000-call smoke cases alongside the binary and ZDT tests.
        for task in ("onemax", "sphere", "rosenbrock", "rastrigin", "ackley"):
            with self.subTest(task=task):
                size = 32 if task == "onemax" else 2
                path = self.invoke(task, 1000, "--task", task, "--dimension", str(size))
                run, trace = self.check_run(path)
                self.assertEqual((run["calls"], run["status"]), ("1000", "budget"))
                self.assertEqual([r["calls"] for r in trace if r["event"] == "checkpoint"],
                                 ["1", "100", "1000"])

    def test_binary_profiles(self):
        for task in ("leadingones", "royalroad8", "trap5"):
            sizes = (30, 65, 130, 255) if task == "trap5" else (32, 64, 128, 256)
            for n in sizes:
                out = self.invoke(f"{task}-{n}", 1000, "--task", task, "--dimension", str(n))
                run, trace = self.check_run(out)
                self.assertEqual(run["objective"], task + "-v1")
                for row in trace:
                    bits = row["genome"]
                    if not bits:
                        continue
                    self.assertEqual(len(bits), n)
                    if task == "leadingones":
                        score = len(bits.split("0")[0])
                    elif task == "royalroad8":
                        score = sum(8 for i in range(0, n, 8) if bits[i:i+8] == "11111111")
                    else:
                        score = sum([4, 3, 2, 1, 0, 5][bits[i:i+5].count("1")]
                                    for i in range(0, n, 5))
                    self.assertEqual(score, int(row["best"]))
                self.assertEqual(int(run["error"]), n - int(run["best"]))

    def test_trap_operators(self):
        hashes, configs, traces = set(), set(), set()
        for i, flags in enumerate([[], ["--crossover", "singlepoints"],
                                   ["--mutation", "multipoint"],
                                   ["--survival", "one_parent_survives"]]):
            out = self.invoke(str(i), 5000, "--task", "trap5", "--dimension", "30", *flags)
            run, trace = self.check_run(out)
            configs.add(run["configuration"])
            hashes.add(next(r["population_sha256"] for r in trace if r["event"] == "initial"))
            traces.add(tuple((r["calls"], r["genome"]) for r in trace))
        self.assertEqual((len(hashes), len(configs), len(traces)), (1, 4, 4))

    def test_historical_champions(self):
        # SHA-256 of the 101 generation/score/genome lines in the 0.1852-0
        # evidence files trace.txt and onemax_mt19937.txt, normalized to LF.
        expected = {
            "builtin": "b032b304e2115dcf581e292a5257d5b91c5d5d193b22d1462bd9efad933535a2",
            "mt19937": "dc909e672308c1ca772f28ed6253684215f4518a99d668c300944ff033977fa0",
        }
        for rng, digest in expected.items():
            output = subprocess.check_output(
                [AUDIT, "64", "19100", "12345678", rng, "fixed", "onemax",
                 "doublepoints", "singlepoint", "parents_die"],
                env=dict(os.environ, BENCH_CHAMPIONS="1", OMP_NUM_THREADS="1",
                         OMP_THREAD_LIMIT="1"), timeout=30)
            rows = [line[9:] for line in output.splitlines() if line.startswith(b"champion ")]
            self.assertEqual(len(rows), 101)
            self.assertEqual(hashlib.sha256(b"\n".join(rows) + b"\n").hexdigest(), digest)

    def test_unsupported_pairs(self):
        for flags in [("--task", "trap5"), ("--task", "leadingones", "--prng", "mt19937"),
                      ("--task", "royalroad8", "--mutation", "multipoint"),
                      ("--task", "trap5", "--dimension", "30", "--prng", "mt19937")]:
            self.assertFalse(self.invoke("bad", 10, *flags, fail=True).exists())

    def test_real_profiles(self):
        for task, lo, hi in [("sphere", -5.12, 5.12), ("rosenbrock", -5, 10),
                             ("ackley", -32.768, 32.768), ("rastrigin", -5.12, 5.12)]:
            initial = set()
            for alg in ("ga", "de", "pso"):
                args = ["--task", task, "--algorithm", alg, "--dimension", "5"]
                out = self.invoke(task + alg, 1000, *args)
                run, trace = self.check_run(out)
                self.assertEqual(run["calls"], "1000")
                self.assertEqual(run["objective"], task + "-v1")
                initial.add(next(r["population_sha256"] for r in trace if r["event"] == "initial"))
                self.assertTrue(run["repairs"] == "" if alg == "pso" else int(run["repairs"]) > 0)
                previous = math.inf
                for row in trace:
                    if not row["genome"]:
                        continue
                    x = list(map(float, row["genome"].split()))
                    self.assertEqual(len(x), 5)
                    self.assertTrue(all(lo <= a <= hi for a in x))
                    squared = sum(a*a for a in x)
                    waves = sum(math.cos(2*math.pi*a) for a in x)
                    value = {
                        "sphere": squared,
                        "rosenbrock": sum(100*(b-a*a)**2 + (1-a)**2 for a, b in zip(x, x[1:])),
                        "ackley": 20 + math.e - 20*math.exp(-0.2*math.sqrt(squared/5))
                                  - math.exp(waves/5),
                        "rastrigin": 50 + squared - 10*waves,
                    }[task]
                    best = float(row["best"])
                    self.assertTrue(math.isclose(best, value, abs_tol=1e-12, rel_tol=1e-12))
                    self.assertLessEqual(best, previous)
                    previous = best
                self.assertEqual(previous, float(run["error"]))
            self.assertEqual(len(initial), 1)
            self.assertNotIn("", initial)

    def test_real_budgets(self):
        for alg in ("ga", "de", "pso"):
            args = ["--task", "sphere", "--algorithm", alg, "--dimension", "2"]
            for budget in (0, 7, 101):
                run, trace = self.check_run(self.invoke(alg + str(budget), budget, *args))
                self.assertEqual(int(run["calls"]), budget)
                self.assertEqual(bool(run["best"]), budget > 0)
                self.assertEqual(sum(r["event"] == "generation" for r in trace), int(budget >= 100))
            run, trace = self.check_run(self.invoke(alg + "fixed", 20000, *args))
            for limit, field in [(1e-2, "hit_1e_2"), (1e-4, "hit_1e_4"), (1e-6, "hit_1e_6")]:
                first = next(r for r in trace if r["best"] and abs(float(r["best"])) <= limit)
                self.assertEqual(first["calls"], run[field])
            early, _ = self.check_run(self.invoke(alg + "early", 20000, *args, "--stop", "target"))
            self.assertEqual(early["calls"], run["hit_1e_6"])
            self.assertEqual(early["status"], "target")
            self.assertEqual(run["calls"], "20000")
        for flags in [("--dimension", "3"), ("--algorithm", "sa"), ("--prng", "mt19937")]:
            self.assertFalse(self.invoke("bad", 10, *args, *flags, fail=True).exists())

    def test_de_parameters(self):
        args = ["--task", "sphere", "--algorithm", "de", "--dimension", "10"]
        default = self.invoke("default", 2000, *args)
        ids, starts, ends = set(), set(), set()
        for i, (weight, cr) in enumerate([(0.8, 0.9), (0.8, 0), (0.8, 1),
                                          (0, 0.9), (2, 0.9)]):
            out = self.invoke(str(i), 2000, *args, "--de-f", str(weight), "--de-cr", str(cr))
            run, trace = self.check_run(out)
            config = json.loads((out / "manifest.json").read_bytes())["configuration"]
            self.assertEqual((config["weight"], config["crossover_probability"]), (weight, cr))
            self.assertEqual(run["calls"], "2000")
            ids.add(run["configuration"])
            starts.add(next(r["population_sha256"] for r in trace if r["event"] == "initial"))
            ends.add(next(r["population_sha256"] for r in trace if r["event"] == "final"))
            if not i:
                self.assertEqual((default / "trace.csv").read_bytes(), (out / "trace.csv").read_bytes())
        self.assertEqual((len(ids), len(starts), len(ends)), (5, 1, 5))
        for flag, value in [("--de-f", "-0.1"), ("--de-f", "2.1"), ("--de-f", "nan"),
                            ("--de-cr", "-0.1"), ("--de-cr", "1.1"), ("--de-cr", "inf")]:
            self.assertFalse(self.invoke("bad", 10, *args, flag, value, fail=True).exists())
        for alg in ("ga", "pso"):
            out = self.invoke("bad", 10, *args, "--algorithm", alg, "--de-f", "0.8", fail=True)
            self.assertFalse(out.exists())

    def test_invalid_and_overwrite(self):
        for flag, value in [("--dimension", "33"), ("--budget", "-1"),
                            ("--seed", "4294967296"), ("--prng", "unknown"),
                            ("--algorithm", "de"), ("--task", "sphere")]:
            out = self.invoke("bad", 10, "--prng", "mt19937", flag, value, fail=True)
            self.assertFalse(out.exists())
        out = self.invoke("reserved", 100)
        before = (out / "SHA256SUMS").read_bytes()
        self.invoke("reserved", 200, fail=True)
        self.assertEqual(before, (out / "SHA256SUMS").read_bytes())
        self.check_run(out)


if __name__ == "__main__":
    unittest.main(argv=[sys.argv[0]])
