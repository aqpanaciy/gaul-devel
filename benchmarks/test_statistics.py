"""Hand-computed examples and offline replay of the small series."""
from copy import deepcopy
import json
from pathlib import Path
import tempfile
import unittest
import sys
from unittest.mock import patch

from compact import compact, inventory, load, validate
from report import compare, distribution, paired, report, success, summarize
from series import execute, plan, schedule

WORKER = Path(sys.argv[1])


class Statistics(unittest.TestCase):
    def hits(self, *costs):
        return success([dict(calls=600, hit=h) for h in costs], "hit")

    def test_partial(self):
        r = self.hits(100, 200, None)
        self.assertEqual((r["hits"], r["rate"], r["ert"]), (2, 2/3, 450))
        self.assertAlmostEqual(r["low95"], .207659599)
        self.assertAlmostEqual(r["high95"], .938508056)
        self.assertEqual((r["hit_mean"], r["hit_median"]), (150, 150))
        self.assertEqual((r["hit_minimum"], r["hit_maximum"]), (100, 200))
        self.assertAlmostEqual(r["hit_sd"], 5000**.5)
        self.assertEqual(success([dict(calls=100, hit=25), dict(calls=40, hit=None)],
                                 "hit")["ert"], 65)

    def test_extremes(self):
        zero = self.hits(None, None, None)
        self.assertEqual((zero["rate"], zero["low95"]), (0, 0))
        self.assertAlmostEqual(zero["high95"], .561497032)
        self.assertIsNone(zero["ert"])
        self.assertIsNone(zero["hit_mean"])
        full = self.hits(1, 200, 600)
        self.assertEqual((full["rate"], full["high95"], full["ert"]), (1, 1, 267))
        self.assertAlmostEqual(full["low95"], .438502968)
        for k in ("rate", "low95", "high95", "hit_median", "ert"):
            self.assertIsNone(self.hits()[k])
        self.assertIsNone(distribution([5])["sd"])
        self.assertEqual(distribution([4, 2, 3])["sd"], 1)

    def test_pairs(self):
        result = paired([-2, 0, 3])
        self.assertEqual(result, dict(pairs=3, wins=1, ties=1, gain=0, low95=-2, high95=3))
        self.assertIsNone(paired([1])["low95"])
        self.assertIsNone(paired([])["gain"])
        groups = {}
        for method, v in (("ga", 2), ("de", 1)):
            groups["sphere", 2, method] = [
                dict(seed=i, initial=str(i), status="budget", seconds=v, error=v, first_hit="")
                for i in range(3)]
        groups["sphere", 2, "de"].reverse()
        effects = list(compare("sphere", 2, "ga", "de", groups))
        self.assertEqual([r["signal"] for r in effects], ["gain", "gain", "insufficient"])
        groups["sphere", 2, "de"][0]["initial"] = "different"
        with self.assertRaisesRegex(ValueError, "unpaired"):
            list(compare("sphere", 2, "ga", "de", groups))

    def test_matrices(self):
        for profile, count in (("smoke", 25), ("pilot", 730), ("regression", 410), ("research", 7300)):
            grid = plan(profile)
            self.assertEqual(len(set(schedule(grid))), count)
            self.assertEqual(len(list(schedule(grid))), count)


class Evidence(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        temp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(temp.cleanup)
        cls.root = Path(temp.name)
        cls.raw, cls.saved = cls.root/"raw", cls.root/"input"
        execute(WORKER, cls.raw, "smoke")
        compact(cls.raw, cls.saved)
        cls.meta, cls.data = load(cls.saved)

    def test_replay(self):
        with patch("subprocess.run", side_effect=AssertionError("unexpected worker")):
            for dest in ("first", "second"):
                report(self.saved, self.root/dest)
        self.assertEqual(inventory(self.root/"first"), inventory(self.root/"second"))
        self.assertEqual(len(self.data), 25)
        self.assertTrue(all(r["status"] == "budget" for r in self.data))

    def test_exclusion(self):
        data = deepcopy(self.data)
        next(r for r in data if r["task"] == "onemax").update(
            status="resource", failure="resource", calls="500", first_hit="2")
        validate(self.meta, data)
        summary, metrics, _ = summarize(self.meta, data)
        row, = [r for r in summary if r["task"] == "onemax"]
        self.assertEqual((row["resource"], row["valid"], row["rate"]), (1, 0, None))
        self.assertTrue(all(r["n"] == int(r["metric"] == "elapsed_all")
                            for r in metrics if r["task"] == "onemax"))

    def test_bad_rows(self):
        for data in (self.data[:-1], self.data+[self.data[0]], self.data[:-1]+[self.data[0]]):
            with self.assertRaises(ValueError):
                validate(self.meta, data)
        for k, v in (("objective", "zdt2-v2"), ("seed", "0"), ("calls", "1001"),
                     ("seconds", "nan"), ("diversity", "-1"), ("replicate", "1"),
                     ("initial", ""), ("configuration", "other"), ("status", "target")):
            with self.subTest(field=k), self.assertRaises(ValueError):
                validate(self.meta, [dict(self.data[0], **{k: v}), *self.data[1:]])
        for key in ("schema", "matrix_sha256", "seed_sha256"):
            meta = deepcopy(self.meta)
            meta["plan"][key] = "unknown"
            with self.assertRaises(ValueError):
                validate(meta, self.data)

    def test_raw(self):
        folder = next(p for p in self.raw.iterdir() if p.is_dir())
        path = folder/"manifest.json"
        sums = folder/"SHA256SUMS"
        old = path.read_bytes()
        self.addCleanup(sums.write_bytes, sums.read_bytes())
        self.addCleanup(path.write_bytes, old)
        path.write_bytes(old+b" ")
        with self.assertRaisesRegex(ValueError, "checksum"):
            compact(self.raw, self.root/"corrupt")
        for key in ("source", "schema", "seed_sha256", "configuration_sha256"):
            manifest = json.loads(old)
            manifest[key] = "wrong"
            path.write_bytes(json.dumps(manifest).encode())
            sums.write_bytes(inventory(folder).encode())
            with self.subTest(key=key), self.assertRaises(ValueError):
                compact(self.raw, self.root/"mixed")


if __name__ == "__main__":
    unittest.main(argv=[sys.argv[0]])
