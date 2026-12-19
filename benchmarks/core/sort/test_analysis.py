"""Regression checks against the compact, versioned K2 evidence."""
import csv
import gzip
import hashlib
import io
import json
from pathlib import Path
import tempfile
import unittest

import analyze

BASE = Path(__file__).resolve().parents[3]/"docs/benchmark/0.1853/core/k2"


class Audit(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.data = json.loads(gzip.decompress((BASE/"measurements.json.gz").read_bytes()))

    def test_replay(self):
        for line in (BASE/"SHA256SUMS").read_text().splitlines():
            sha, name = line.split("  ")
            self.assertEqual(hashlib.sha256((BASE/name).read_bytes()).hexdigest(), sha)
        with tempfile.TemporaryDirectory() as work:
            folder = Path(work)/"replay"
            analyze.save(self.data, folder)
            for name in ("summary.csv", "manifest.json"):
                self.assertEqual((folder/name).read_bytes(), (BASE/name).read_bytes())

    def test_invalid_trials(self):
        files = self.data["builds"]["gcc"]["initial"]
        for file, field, invalid in [("keys", "path", "shuffle"), ("partial", "keep", "0"),
                                     ("full", "ns", "nan"), ("full", "allocations", "0"),
                                     ("cycle1000", "sorts", "3"),
                                     ("survival", "survivors", "0"), ("survival", "sort", "1e10")]:
            row = next(csv.DictReader(io.StringIO(files[file])))
            with self.subTest(file=file, field=field), self.assertRaises(ValueError):
                analyze.validate(dict(row, **{field: invalid}), file)

    def test_pairing(self):
        raw = self.data["builds"]["gcc"]["initial"]["full"]
        header, first, second, _ = raw.split("\n", 3)
        bad = second.rsplit(",", 1)[0] + ",ffffffffffffffff"
        for lines, reason in [([first, first], "duplicate"), ([first], "incomplete"),
                              ([first, bad], "outcome mismatch")]:
            item = {"initial": {"full": "\n".join([header]+lines)}}
            with self.subTest(reason=reason), self.assertRaisesRegex(ValueError, reason):
                list(analyze.aggregate(item, "gcc", "initial", {}))


if __name__ == "__main__":
    unittest.main()
