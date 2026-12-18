"""Audit call accounting, independent noise and frame use."""
import sys
import subprocess
import unittest

from robustness import STEP, measure
from rotation import matrix
from scaling import PROFILES, measure as scale

WORKER = sys.argv.pop(1)


class RobustnessTest(unittest.TestCase):
    def test_scaling(self):
        q = matrix(10, 1)
        prefixes = set()
        for index in (0, 1, 2, 3, 5):
            profile = PROFILES[index]
            with self.subTest(profile=profile):
                rows = scale(WORKER, (10, 1, 185516, "shade", profile), q)
                prefixes.add(rows[0]["prefix"])
                if profile[0] == "central100":
                    control = measure(WORKER, ("rastrigin", 10, 1, 185516, "shade",
                                               "hessian", STEP, 0), q)
                    self.assertEqual(rows[0]["error"], control["error"])
                    self.assertEqual(rows[0]["strict"], control["first"])
        self.assertEqual(len(prefixes), 1)
        args = [WORKER, "rastrigin", "10", "185516", "jade", "forward", "0.0005", "201"]
        self.assertNotEqual(subprocess.run(args, text=True, input=q).returncode, 0)

    def test_subnormal_gain(self):
        # A gain of 2^-1073 at call 599801 once produced NaN in SHADE.
        from scaling import REF, load_matrix
        rows = scale(WORKER, (40, 10, 185516, "shade", PROFILES[0]),
                     load_matrix(REF, 40, 10))
        self.assertTrue(rows[-1]["strict"])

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
