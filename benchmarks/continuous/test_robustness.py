"""Audit call accounting, independent noise and frame use."""
import sys
import unittest

from robustness import STEP, measure
from rotation import matrix

WORKER = sys.argv.pop(1)


class RobustnessTest(unittest.TestCase):
    def test_policies(self):
        starts = set()
        q = matrix(20, 1)
        for policy, fits in (("axes", 0), ("eigen", 0), ("hessian", 1),
                             ("periodic", 5), ("refresh100", 10), ("auto", 1)):
            with self.subTest(policy=policy):
                case = ("rastrigin", 20, 1, 185390, "jade", policy, STEP, 0)
                data = measure(WORKER, case, q)
                starts.add(data["initial"])
                self.assertEqual(data["fits"], fits)
                if policy == "auto":
                    self.assertTrue(all(data[k] for k in ("axes", "eigen", "other")))
        self.assertEqual(len(starts), 1)

    def test_noise_and_deadline(self):
        q = matrix(20, 1)
        case = ("rastrigin", 20, 1, 185390, "shade", "hessian", STEP, 1e-6)
        a = measure(WORKER, case, q)
        self.assertEqual(a, measure(WORKER, case, q))
        timed = measure(WORKER, case, q, 150)
        self.assertEqual(a["initial"], timed["initial"])

    def test_wide(self):
        case = ("rastrigin", 100, 10, 185516, "jade", "hessian", STEP, 0)
        data = measure(WORKER, case, matrix(100, 10))
        self.assertEqual(data["probes"], 20001)
        self.assertEqual(data["other"], 79899)


if __name__ == "__main__":
    unittest.main()
