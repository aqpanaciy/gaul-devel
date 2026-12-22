"""Audit standalone solver prefixes against individual objective callbacks."""
from pathlib import Path
import subprocess
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from portability import TOLERANCE, evaluate

WORKER = sys.argv.pop(1)


class Local(unittest.TestCase):
    def trace(self, task, n, method, budget, single=False):
        cmd = [WORKER, task, str(n), method, "185400", str(budget), "--trace"]
        if single:
            cmd.append("--single")
        pool, *lines = subprocess.check_output(cmd, text=True).splitlines()
        starts = pool.split()
        self.assertEqual(len(starts), 100)
        probes, block = [], []
        index = 0
        for line in lines:
            fields = line.split()
            if fields[0] == "probe":
                if not block:
                    self.assertEqual(fields[2], starts[index])
                score = float(fields[1])
                x = list(map(float, fields[2].split(",")))
                self.assertEqual(len(x), n)
                absolute, relative = TOLERANCE[task]
                self.assertAlmostEqual(evaluate(task, x), score, delta=absolute+relative*abs(score))
                block.append((score, fields[2]))
                probes.append(line)
            else:
                self.assertEqual(fields[0], "block")
                self.assertEqual(int(fields[1]), len(block))
                if method == "hill":
                    self.assertEqual(int(fields[2]), 0)
                for j, target in enumerate((.01, .0001, .000001)):
                    first = next((k for k, (v, _) in enumerate(block, 1) if abs(v) <= target), 0)
                    self.assertEqual(int(fields[3+j]), first)
                self.assertEqual((float(fields[6]), fields[7]), min(block, key=lambda x: x[0]))
                index += 1
                block.clear()
        self.assertFalse(block)
        self.assertEqual(len(probes), budget)
        self.assertEqual(index, 1 if single else (budget+9999)//10000)
        return pool, probes

    def test_prefix(self):
        for task, n in zip(TOLERANCE, (2, 5, 10, 20)):
            pools = set()
            for method in ("simplex", "hill"):
                pool, full = self.trace(task, n, method, 101)
                pools.add(pool)
                for cap in (0, 1, n, n+1, 37, 101):
                    with self.subTest(task=task, method=method, cap=cap):
                        self.assertEqual(self.trace(task, n, method, cap), (pool, full[:cap]))
            self.assertEqual(len(pools), 1)

    def test_restart(self):
        for method in ("simplex", "hill"):
            pool, multi = self.trace("sphere", 2, method, 10001)
            other, single = self.trace("sphere", 2, method, 10001, True)
            self.assertEqual(pool, other)
            self.assertEqual(multi[:10000], single[:10000])
            self.assertNotEqual(multi[-1], single[-1])

    def test_invalid(self):
        for method, budget in (("bad", "1"), ("hill", "-1"), ("simplex", "100001")):
            result = subprocess.run([WORKER, "sphere", "2", method, "1", budget])
            self.assertNotEqual(result.returncode, 0)


if __name__ == "__main__":
    unittest.main()
