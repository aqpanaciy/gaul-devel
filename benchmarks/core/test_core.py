"""Exercise the quick matrix and reject corrupted measurements."""
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

from report import report, validate
from run import digest

BUILD = Path(sys.argv[1])


class Study(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        tmp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(tmp.cleanup)
        base = Path(tmp.name)
        cls.folder = base/"quick"
        subprocess.run([sys.executable, "-B", str(Path(__file__).with_name("run.py")), str(BUILD),
                        str(cls.folder), "--quick", "--revision", "test"], check=True)
        cls.meta = json.loads((cls.folder/"manifest.json").read_bytes())
        cls.rows = [json.loads(row) for row in (cls.folder/"raw.jsonl").read_bytes().splitlines()]

    def test_roundtrip(self):
        self.assertEqual(len(self.rows), 16)
        self.assertEqual(len(validate(self.meta, self.rows)), 6)
        out = self.folder/"report"
        report(out, [self.folder])
        for line in (out/"SHA256SUMS").read_text().splitlines():
            sha, file = line.split("  ")
            self.assertEqual(sha, digest(out/file))

    def test_corruption(self):
        with self.assertRaises(ValueError):
            validate(self.meta, self.rows[:-1])
        for mode, field, value in [("clean", "calls", "669"), ("phases", "survival", "999999"),
                                   ("counts", "shifts", "56999"), ("trace", "trace", []),
                                   ("clean", "status", "timeout"), ("phases", "genome", "0")]:
            rows = list(self.rows)
            i = next(i for i, r in enumerate(rows) if r["mode"] == mode)
            rows[i] = dict(rows[i], **{field: value})
            with self.subTest(field=field), self.assertRaises(ValueError):
                validate(self.meta, rows)

    def test_trace(self):
        baseline = next(r for r in self.rows if r["mode"] == "trace")
        self.assertEqual(baseline["genome"], "fde7df75f377dade")
        self.assertEqual(baseline["trace"][-1], ["3", "100", "670", "d1296d4745bbcf58", "194b9bff78102f87"])
        other = self.folder/"changed"
        other.mkdir()
        (other/"manifest.json").write_bytes((self.folder/"manifest.json").read_bytes())
        rows = json.loads(json.dumps(self.rows))
        next(r for r in rows if r["mode"] == "trace")["trace"][1][3] = "0"*16
        (other/"raw.jsonl").write_text("".join(json.dumps(r)+"\n" for r in rows))
        with self.assertRaisesRegex(ValueError, "trace"):
            report(self.folder/"negative", [self.folder, other])

    def test_timeout(self):
        rows = [dict(n=50000, generations=3, seed=1, mode=m, id=f"50000-3-1-{m}",
                     status=s, elapsed=60.1)
                for m, s in [("clean", "timeout"), ("phases", "skipped_after_timeout")]]
        matrix = [[50000, 3, 1, m] for m in ("clean", "phases")]
        self.assertFalse(validate(dict(self.meta, matrix=matrix), rows))
        with self.assertRaises(ValueError):
            validate(dict(self.meta, matrix=matrix[1:]), rows[1:])


if __name__ == "__main__":
    unittest.main(argv=[sys.argv[0]])
