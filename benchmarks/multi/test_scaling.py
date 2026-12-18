"""Small deterministic tests for variable-size and cost-controlled trials."""
from pathlib import Path
import struct
import subprocess
import sys
import unittest

from scaling import measure, SIZES

WORKER = Path(sys.argv[1])


class Scaling(unittest.TestCase):
    def test_population(self):
        for size in SIZES:
            with self.subTest(size=size):
                traces = []
                for alg, cost in (("scan", 0), ("heap", 0), ("heap", 256)):
                    row, trace, fronts = measure(WORKER, "zdt3", 185300, size,
                                                 "hybrid_100", alg, cost, 4*size)
                    self.assertEqual(row["generations"], 3)
                    self.assertEqual(row["mutants"], 3*size//10-int(size == 250))
                    self.assertEqual(len(fronts), 4)
                    self.assertEqual(len(trace), 4*size*32)
                    traces.append(trace)
                self.assertEqual(traces[0], traces[1])
                self.assertEqual(traces[0], traces[2])

    def test_alternation(self):
        for mode in ("nsga2", "maximin_100", "hybrid_100", "hybrid_rank_100"):
            for count, mutants in ((2, 26), (3, 50), (4, 76)):
                row, _, _ = measure(WORKER, "zdt1", 185301, 250, mode, "scan", 0, count*250)
                self.assertEqual(row["mutants"], mutants)

    def test_legacy(self):
        _, trace, _ = measure(WORKER, "zdt2", 185300, 100, "maximin_100", "scan", 0, 1000)
        data = subprocess.check_output([str(WORKER), "30", "1000", "185300",
                                        "builtin", "fixed", "zdt2", "maximin_100"])
        expected = []
        for line in data.splitlines():
            fields = line.split()
            if fields[0] == b"point":
                expected.extend(map(float, fields[1:]))
            if fields[0] == b"survivors":
                expected.extend(map(float, fields[4:]))
        self.assertEqual(trace, struct.pack("=4000d", *expected))

    def test_reject(self):
        for size, cost, budget in ((0, 0, 1000), (200, 0, 1000), (100, 1, 1000),
                                   (500, 256, 999), (1000, 0, 101000)):
            result = subprocess.run([str(WORKER), "30", str(budget), "185300", "builtin",
                                     "scale_scan", "zdt2", "nsga2", str(size), str(cost)],
                                    capture_output=True)
            self.assertNotEqual(result.returncode, 0)
            self.assertEqual(result.stdout, b"")


if __name__ == "__main__":
    unittest.main(argv=[sys.argv[0]])
