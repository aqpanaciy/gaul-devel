"""Exercise the CLI and the separately instrumented callback path."""
import csv
import hashlib
import json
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
