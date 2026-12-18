"""Check deterministic basis selection and partial restart accounting."""
import sys
import unittest

from basis import METHODS, measure
from rotation import matrix
from recovery import measure as recover

WORKER = sys.argv.pop(1)


class BasisTest(unittest.TestCase):
    def test_recovery(self):
        for n in (10, 20):
            starts = set()
            for frame in ("directional", "hessian", "multi", "steps"):
                with self.subTest(n=n, frame=frame):
                    args = WORKER, ("rastrigin", n, 1, 185390, "jade", frame), matrix(n, 1)
                    result = recover(*args)
                    starts.add(result["initial"])
                    self.assertEqual(result, recover(*args))
                    if frame != "steps":
                        self.assertGreater(result["score"], .95)
            self.assertEqual(len(starts), 1)

    def test_replay(self):
        for method in METHODS:
            for frame, reset in (("axes", "none"), ("eigen", "box"), ("switch", "local"),
                                 ("known", "none")):
                with self.subTest(method=method, frame=frame):
                    args = WORKER, ("rastrigin", 10, 1, 185390, method, frame, reset), matrix(10, 1)
                    result = measure(*args)
                    self.assertEqual(result, measure(*args))
                    if reset != "none":
                        self.assertGreater(result["resets"], 0)


if __name__ == "__main__":
    unittest.main()
