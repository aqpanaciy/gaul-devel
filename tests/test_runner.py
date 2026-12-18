"""Exercise the runner independently of known failures in the GAUL library."""
import contextlib
import io
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch

import run_tests


def prng(failed):
    return (b"chisq = 150 - FAILED\n" * failed +
            b"chisq = 100 - PASSED\n" * (200 - failed) +
            b"Routines produce sufficiently random numbers.\n")


class RunnerTest(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        for test in run_tests.GOLDEN:
            (self.root / (test + ".out")).write_bytes(b"ok\n")
        (self.root / "test_de_binomial.out").write_bytes(b"ok\n")
        (self.root / "test_moga_best.out").write_bytes(b"best\n")
        (self.root / "test_moga.out").write_bytes(b"scalar\n")

    def suite(self, *, code=0, output=b"ok\r\n", error=None, require_slang=False,
              slang=False):
        def simulate(command, *, cwd, stdout, **kwargs):
            name = Path(command[0]).stem
            if name == "test_ga":
                if error:
                    raise error
                stdout.write(output)
                return subprocess.CompletedProcess(command, code)
            if name == "test_prng":
                stdout.write(prng(30))
            elif name == "test_moga":
                stdout.write(b"scalar\n" if "--legacy-best" in command else b"best\n")
            elif name == "test_io":
                (cwd / command[-1]).write_bytes(b"population")
                stdout.write(b"With score = 1.0\n")
            elif name == "test_slang":
                if slang:
                    self.assertFalse((cwd / "test.pop").exists())
                    (cwd / "test.pop").write_bytes(b"population")
                    stdout.write(b"legacy\n" if "--legacy-sus" in command else b"current\n")
                else:
                    stdout.write(b"Support for S-Lang was not compiled.\n")
            else:
                stdout.write(b"ok\r\n")
            return subprocess.CompletedProcess(command, 0)

        argv = ["run_tests.py", "--reports", str(self.root), "--references", str(self.root)]
        if require_slang:
            argv.append("--require-slang")
        with patch.object(sys, "argv", argv), patch.object(subprocess, "run", simulate):
            with contextlib.redirect_stdout(io.StringIO()):
                return run_tests.main()

    def test_normalization_and_skips(self):
        self.assertEqual(self.suite(), 0)
        data = json.loads(next(self.root.glob("run-*/results.json")).read_text())
        self.assertEqual([x["name"] for x in data if x["status"] == "SKIP"],
                         ["test_slang"])

    def test_required_slang_cannot_skip(self):
        self.assertEqual(self.suite(require_slang=True), 1)

    def test_slang_requires_both_exact_trajectories(self):
        current = self.root / "test_slang_fisher_yates.log"
        legacy = self.root / "test_slang.log"
        current.write_bytes(b"current\n")
        legacy.write_bytes(b"legacy\n")
        self.assertEqual(self.suite(require_slang=True, slang=True), 0)
        legacy.write_bytes(b"current\n")
        self.assertEqual(self.suite(require_slang=True, slang=True), 1)
        legacy.write_bytes(b"legacy\n")
        current.write_bytes(b"legacy\n")
        self.assertEqual(self.suite(require_slang=True, slang=True), 1)

    def test_moga_requires_both_exact_trajectories(self):
        for name in ("test_moga_best.out", "test_moga.out"):
            path = self.root / name
            original = path.read_bytes()
            path.write_bytes(b"changed\n")
            self.assertEqual(self.suite(), 1)
            path.write_bytes(original)

    def test_de_requires_corrected_reference(self):
        (self.root / "test_de.out").write_bytes(b"ok\n")
        (self.root / "test_de_binomial.out").write_bytes(b"wrong\n")
        self.assertEqual(self.suite(), 1)
        self.assertIn(b"-wrong", next(self.root.glob("run-*/test_de.diff")).read_bytes())

    def test_changed_reference(self):
        (self.root / "test_ga.out").write_bytes(b"wrong\n")
        self.assertEqual(self.suite(), 1)
        self.assertIn(b"-wrong", next(self.root.glob("run-*/test_ga.diff")).read_bytes())

    def test_nonzero_with_correct_output(self):
        self.assertEqual(self.suite(code=7), 1)

    def test_missing_and_timeout(self):
        self.assertEqual(self.suite(error=FileNotFoundError("missing")), 1)
        self.assertEqual(self.suite(error=subprocess.TimeoutExpired("ga", 1)), 1)

    def test_bad_values_even_if_reference_matches(self):
        for value in (b"-nan(ind)", b"Inf", b"FAILED"):
            (self.root / "test_ga.out").write_bytes(value)
            self.assertEqual(self.suite(output=value), 1)

    def test_prng_threshold_and_truncation(self):
        self.assertIsNone(run_tests.check_prng(prng(30)))
        self.assertTrue(run_tests.check_prng(prng(31)))
        self.assertTrue(run_tests.check_prng(prng(0)[20:]))


if __name__ == "__main__":
    unittest.main()
