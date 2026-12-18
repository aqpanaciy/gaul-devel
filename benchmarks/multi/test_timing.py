"""Verify event equivalence independently of any timing thresholds."""
from pathlib import Path
import struct
import subprocess
import sys
import unittest

from timed import FRAME, measure

WORKER = Path(sys.argv[1])


class Timing(unittest.TestCase):
    def test_trace(self):
        for mode in ("maximin_100", "hybrid_100", "hybrid_rank_100"):
            with self.subTest(mode=mode):
                rows = [measure(WORKER, "zdt3", 185300, mode, alg) for alg in ("scan", "heap")]
                a, b = [raw for _, raw in rows]
                length = min(len(a), len(b))
                self.assertEqual(a[:length], b[:length])
                self.assertEqual(rows[0][0]["fixed_sha256"], rows[1][0]["fixed_sha256"])
                expected = []
                normal = subprocess.check_output([str(WORKER), "30", "1000", "185300",
                                                  "builtin", "fixed", "zdt3", mode])
                for event in normal.splitlines():
                    fields = event.split()
                    if fields[0] == b"point":
                        expected.extend(map(float, fields[1:]))
                    if fields[0] == b"survivors":
                        expected.extend(map(float, fields[4:]))
                self.assertEqual(struct.pack("=4000d", *expected), a[:10*FRAME])

    def test_unsupported(self):
        for mode in ("best_set", "nsga2", "hybrid_180"):
            result = subprocess.run([str(WORKER), "30", "500000", "185300", "builtin",
                                     "clock_heap", "zdt1", mode], capture_output=True)
            self.assertNotEqual(result.returncode, 0)
            self.assertEqual(result.stdout, b"")


if __name__ == "__main__":
    unittest.main(argv=[sys.argv[0]])
