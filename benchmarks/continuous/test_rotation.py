"""Exercise the timed worker without asserting machine-specific throughput."""
import hashlib
import subprocess
import sys
import unittest

from rotation import METHODS, matrix, run

WORKER = sys.argv.pop(1)


class RotationTest(unittest.TestCase):
    def test_identity(self):
        for method in METHODS:
            with self.subTest(method=method):
                baseline = subprocess.check_output(
                    [WORKER, "rastrigin", "10", "185390", method], text=True).splitlines()
                measured = run(WORKER, "rastrigin", 10, 185390, method, matrix(10, 0))
                self.assertEqual(measured["initial"], hashlib.sha256(baseline[0].encode()).hexdigest())
                calls, error, _, _, hit, _ = baseline[-1].split()
                self.assertEqual(measured["100k_calls"], int(calls))
                self.assertEqual(measured["100k_error"], float(error))
                self.assertEqual(measured["100k_hit"], int(hit))

    def test_rotated(self):
        for task in ("ellipsoid", "rosenbrock"):
            with self.subTest(task=task):
                q = matrix(20, 1)
                a, b = [run(WORKER, task, 20, 185390, method, q) for method in METHODS]
                self.assertEqual(a["initial"], b["initial"])
                for result in (a, b):
                    self.assertLessEqual(result["50ms_calls"], result["100ms_calls"])
                    self.assertGreaterEqual(result["50ms_error"], result["100ms_error"])

    def test_invalid_matrix(self):
        command = [WORKER, "sphere", "10", "185390", "jade", "rotated"]
        for q in ("", "0 " * 100, "nan " * 100):
            self.assertNotEqual(subprocess.run(command, input=q, text=True).returncode, 0)


if __name__ == "__main__":
    unittest.main()
