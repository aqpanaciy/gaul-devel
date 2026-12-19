"""Verify the completed proof from raw rows and test timing decisions."""
import json
import math
import sys
import unittest
from pathlib import Path

import detect as k6

POLICY = json.loads((k6.HERE/"reference.json").read_text())["timing"]


class Decisions(unittest.TestCase):
    def test_outlier(self):
        self.assertEqual(k6.assess([1.0]*11+[9.0], POLICY)["state"], "pass")

    def test_mixed(self):
        self.assertEqual(k6.assess([1.2]*8+[1.0]*4, POLICY)["state"], "review")

    def test_repeat(self):
        self.assertEqual(k6.decision(["slow", "slow"]), "regression")
        for states in (["slow"], ["slow", "pass"], ["review", "slow"], ["review", "pass"]):
            self.assertEqual(k6.decision(states), "inconclusive")

    def test_invalid(self):
        for values in ([1.0]*11, [1.0]*11+[math.nan], [0.0]*12):
            with self.assertRaises(ValueError):
                k6.assess(values, POLICY)

    def test_incompatible(self):
        ref = json.loads((k6.DATA/"k3/gcc/manifest.json").read_text())
        spec = json.loads((k6.HERE/"reference.json").read_text())
        control = dict(compiler=ref["compiler"], pointer_bytes=8, features=spec["features"]["gcc"])
        for update in (dict(compiler="other"), dict(pointer_bytes=4), dict(features={})):
            with self.assertRaises(ValueError):
                k6.reference("gcc", [control, dict(control, **update)])


def verify(d):
    check = k6.require
    names = {"manifest.json", "result.json", "summary.csv", "report.md",
             "trace.csv", "timings.csv", "counters.csv"}
    for line in (d/"SHA256SUMS").read_text().splitlines():
        digest, name = line.split()
        check(name in names and k6.digest(d/name) == digest, name)
        names.remove(name)
    check(not names, names)
    m = json.loads((d/"manifest.json").read_text())
    check(m["schema"] == "gaul-core-k6-v1" and m["reference_sha256"] == k6.spec_hash(), "version")
    spec, ref = k6.reference(m["host"], [m["control"], m["candidate"]])
    report = json.loads((d/"result.json").read_text())
    check(report["status"] == "pass" and report["scope"] == "fault injection", report["status"])
    results = report["results"]
    check(set(results) == set(k6.MODES), "scenarios")
    for mode in k6.MODES:
        target = "pass" if mode in ("clean", "replay") else "regression"
        check(results[mode]["status"] == target, mode)

    traces = k6.table(d/"trace.csv")
    counters = k6.table(d/"counters.csv")
    seeds = spec["seeds"]
    keys = {(mode, case, seed) for seed in seeds for mode in ("clean", "replay")
            for case in k6.POLICIES.values()}
    keys.update((mode, "onemax", seed) for seed in seeds for mode in ("evaluation", "stability"))
    for r in traces:
        mode, case, seed = r["mode"], r["case"], int(r["seed"])
        keys.remove((mode, case, seed))
        expected = ref["events"][case, seed]
        check(r["reference"] == expected["sha256"], r)
        check((r["candidate"] == r["reference"]) == (mode in ("clean", "replay")), r)
        check(int(r["calls"]) == int(expected["calls"]) + (mode == "evaluation"), r)
    check(not keys, keys)
    for mode, metric in (("lookup", "id_calls"), ("shift", "shifts"),
                         ("evaluation", "calls"), ("stability", "id")):
        result = results[mode]
        check(result["detected"] and [f["seed"] for f in result["findings"]] == seeds, mode)
        check(all(f["field"] == metric for f in result["findings"]), mode)
    for mode in ("clean", "lookup", "shift", "replay"):
        for seed in seeds:
            group = [r for r in counters if r["mode"] == mode and int(r["seed"]) == seed]
            rows = {r["phase"]: r for r in group}
            check(len(group) == len(rows), "duplicate phase")
            diff = k6.count_diff(rows, ref, seed)
            if mode in ("clean", "replay"):
                check(diff is None, diff)
            else:
                check(dict(seed=seed, **diff) in results[mode]["findings"], mode)

    samples = k6.table(d/"timings.csv")
    expected = set()
    for mode in ("clean", "slow", "replay"):
        states = []
        for attempt, result in enumerate(results[mode]["series"], 1):
            pairs = []
            for r in samples:
                if r["mode"] == mode and int(r["attempt"]) == attempt:
                    ratio = float(r["candidate_ms"])/float(r["control_ms"])
                    check(ratio == float(r["ratio"]), r)
                    if int(r["round"]):
                        pairs.append(ratio)
            expected.update((mode, attempt, i, s) for i in range(POLICY["rounds"]+1) for s in seeds)
            check(k6.assess(pairs, POLICY) == result, result)
            states.append(result["state"])
        check(k6.decision(states) == results[mode]["status"], states)
    for r in samples:
        expected.remove((r["mode"], int(r["attempt"]), int(r["round"]), int(r["seed"])))
    check(not expected, expected)
    print(d, "proof verified")


if __name__ == "__main__":
    for directory in sys.argv[1:]:
        verify(Path(directory))
    unittest.main(argv=[sys.argv[0]])
