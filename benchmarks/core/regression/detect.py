"""K6: strict event and counter checks plus paired, confirmatory timing."""
import argparse
import csv
import json
import math
import os
import platform
import re
import statistics
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent / "trajectory"))
from run import encode, executable, first, sha, write  # noqa: E402

ROOT = HERE.parents[2]
DATA = ROOT / "docs/benchmark/0.1853/core"
POLICIES = {"die": "onemax", "survive": "survive", "one": "one_parent",
            "rescore": "rescore", "best": "best_set", "pareto": "zdt3"}
COLUMNS = ("phase size capacity deaths messages evaluations digest ms id_calls id_slots "
           "rank_calls rank_slots free_calls free_slots shifts sentinels logical_bytes "
           "growths allocs reallocs frees requested peak live").split()
MODES = ["clean", "lookup", "shift", "evaluation", "stability", "slow", "replay"]


def require(ok, message):
    if not ok:
        raise ValueError(message)


def dump(path, obj):
    path.write_bytes((json.dumps(obj, indent=2, allow_nan=False) + "\n").encode())


def table(path):
    with path.open(newline="") as stream:
        return list(csv.DictReader(stream))


def digest(path):
    return sha(path.read_bytes())


def spec_hash():
    return sha((HERE / "reference.json").read_text(encoding="utf-8").encode())


def build_info(build):
    configs, hashes = [], {}
    for mode, names in (("OFF", ["fitness", "trajectory"]), ("ON", ["entities"])):
        folder = build / mode
        cache = (folder / "CMakeCache.txt").read_text()
        require(f"COUNTS:BOOL={mode}" in cache and "CMAKE_BUILD_TYPE:STRING=Release" in cache,
                f"incompatible mode in {folder}")
        features = dict(re.findall(r"^GAUL_(OPENMP|PTHREADS|FORK|MPI|SLANG):BOOL=(ON|OFF)$",
                                   cache, re.MULTILINE))
        compiler = next((folder / "CMakeFiles").glob("*/CMakeCCompiler.cmake"))
        match = re.search(r'set\(CMAKE_C_SIZEOF_DATA_PTR "(\d+)"', compiler.read_text())
        require(match, "CMake did not report pointer size")
        width = int(match[1])
        configs.append(((folder / "compiler.txt").read_text().strip(), width, features))
        hashes[mode] = digest(Path((folder / "library.txt").read_text().strip()))
        for name in names:
            hashes[name] = digest(executable(folder, name))
    require(configs[0] == configs[1], "mixed build settings")
    return dict(compiler=configs[0][0], pointer_bytes=configs[0][1], features=configs[0][2], hashes=hashes)


def reference(host, builds):
    spec = json.loads((HERE / "reference.json").read_text())
    require(spec["version"] == "gaul-core-reference-v1", "unknown reference")
    for path, expected in spec["files"].items():
        require(digest(DATA/path) == expected, f"invalid reference checksum {path}")
    metadata = {}
    for i in range(1, 6):
        base = DATA / f"k{i}"
        if i != 2:
            base /= host
        meta = json.loads((base / "manifest.json").read_text())
        require(meta["schema"] == f"gaul-core-k{i}-v1", f"unsupported K{i}")
        metadata[i] = meta
    for build in builds:
        require(build["compiler"] == metadata[3]["compiler"] == metadata[4]["compiler"]
                == metadata[5]["control"]["compiler"], "compiler or flags differ from reference")
        require(build["pointer_bytes"] == spec["pointer_bytes"], "incompatible ABI")
        require(build["features"] == spec["features"][host], "incompatible GAUL options")
    require(spec["threads"] == metadata[3]["threads"] == metadata[4]["threads"] ==
            metadata[5]["threads"] == 1, "incompatible thread count")
    require(all(metadata[i]["seeds"] == spec["seeds"] for i in (3, 4, 5)), "incompatible seeds")
    k2 = {r["case"] for r in table(DATA/"k2/summary.csv") if r["group"] == "survival"
          and r["mode"] == "gaul" and r["n"] == str(spec["n"])
          and r["build"] == ("x64" if host == "msvc" else host)}
    require(k2 == set(POLICIES), "missing K2 policies")
    def rows(i, name="runs"):
        return table(DATA/f"k{i}"/host/(name+".csv"))
    return spec, dict(
        champions={r["id"]: r for r in rows(1)},
        counts={(int(r["seed"]), r["phase"]): r for r in rows(3, "counters")
                if int(r["n"]) == spec["n"]},
        states={(int(r["seed"]), r["phase"]): r for r in rows(3, "trace")
                if int(r["n"]) == spec["n"]},
        timing={int(r["seed"]): r for r in rows(4) if r["case"] == "onemax"
                and int(r["n"]) == spec["timing"]["n"] and r["sin"] == "0"},
        events={(r["case"], int(r["seed"])): r for r in rows(5) if int(r["n"]) == spec["n"]})


def worker(build, mode, name, args, fault=""):
    env = os.environ.copy()
    env.pop("K6_FAULT", None)
    if fault:
        env["K6_FAULT"] = fault
    proc = subprocess.run([executable(build/mode, name), *map(str, args)], env=env,
                          text=True, capture_output=True, timeout=90)
    require(not proc.returncode, f"{name} exited {proc.returncode}: {proc.stderr[-300:]}")
    return (proc.stderr if name == "entities" else proc.stdout).splitlines()


def counters(build, seed, n, fault):
    rows = {}
    for line in worker(build, "ON", "entities", [n, seed], fault):
        parts = line.split(",")
        require(len(parts) == len(COLUMNS) and parts[0] not in rows, "invalid K3 row")
        rows[parts[0]] = dict(zip(COLUMNS, parts))
    return rows


def count_diff(actual, ref, seed):
    expected = {p for s, p in ref["counts"] if s == seed}
    require(expected and set(actual) == expected, "missing or unexpected phase")
    for phase, row in actual.items():
        key = seed, phase
        for field in COLUMNS[1:]:
            if field == "ms":
                continue
            counter = field in ref["counts"][key]
            old = (ref["counts"] if counter else ref["states"])[key][field]
            if (int(row[field]) > int(old) if counter else row[field] != old):
                return dict(phase=phase, field=field, expected=old, actual=row[field])
    return None


def events(build, seed, n, case, fault):
    action = "swap" if fault == "stability" else "run"
    return [s.split(",") for s in worker(build, "OFF", "trajectory", [case, seed, action, n], fault)]


def confirm_stream(rows, ref, case, seed, n):
    old = ref["events"][case, seed]
    require(sha(encode(rows)) == old["sha256"], f"K5 control mismatch {case} {seed}")
    if case == "onemax":
        champion = ref["champions"][f"{n}-3-{seed}-clean"]
        best = rows[-n][9]
        require(int(best[::-1], 2) == int(champion["genome"], 16) and
                best.count("1") == int(champion["best"]), "K1 best differs")


def assess(ratios, policy):
    require(len(ratios) == policy["rounds"]*3 and all(math.isfinite(x) and x > 0 for x in ratios),
            "invalid timing series")
    ratio = statistics.median(ratios)
    votes = sum(x >= policy["slow"] for x in ratios)
    state = "pass"
    if ratio >= policy["slow"] and votes >= policy["votes"]:
        state = "slow"
    elif ratio >= policy["review"]:
        state = "review"
    return dict(state=state, median_ratio=ratio, votes=votes)


def decision(states):
    if states == ["pass"]:
        return "pass"
    if states == ["slow", "slow"]:
        return "regression"
    return "inconclusive"


def timed(build, seed, spec, delay, old):
    n = spec["timing"]["n"]
    lines = worker(build, "OFF", "fitness", [n, seed, 0, delay])
    fields = lines[-1].split(",")
    require(fields[:4] == ["run", str(n), old["calls"], old["final"]], "K4 work or result changed")
    ms = float(fields[4])
    require(math.isfinite(ms) and ms > 0, "invalid duration")
    return ms


def timing(builds, spec, ref, mode, samples, out):
    policy = spec["timing"]
    series = []
    for attempt in (1, 2):
        ratios = []
        for r in range(-1, policy["rounds"]):
            for i, seed in enumerate(spec["seeds"]):
                reverse = (r+i+attempt) % 2
                pair = [0, 0]
                for side in (reverse, 1-reverse):
                    delay = 256 if side and mode == "slow" else 0
                    pair[side] = timed(builds[side], seed, spec, delay, ref["timing"][seed])
                ratio = pair[1]/pair[0]
                samples.append(dict(mode=mode, attempt=attempt, round=r+1, seed=seed,
                                    first="candidate" if reverse else "control",
                                    control_ms=pair[0], candidate_ms=pair[1], ratio=ratio))
                if r >= 0:
                    ratios.append(ratio)
        series.append(assess(ratios, policy))
        write(out/"timings.csv", samples)
        if series[-1]["state"] == "pass":
            break
    return dict(status=decision([s["state"] for s in series]), series=series)


def run(args):
    control, candidate, out = args.control, args.candidate, args.out
    builds = [build_info(path) for path in (control, candidate)]
    spec, ref = reference(args.host, builds)
    for rev in (args.revision, args.candidate_revision or args.revision):
        require(re.fullmatch("[0-9a-f]{40}", rev), "full Git revision required")
    command = ["python", "-B", "benchmarks/core/regression/detect.py", "CONTROL", "CANDIDATE",
               "NEW_OUTPUT", "--host", args.host, "--revision", args.revision,
               "--candidate-revision", args.candidate_revision or args.revision]
    if args.prove:
        command.append("--prove")
    if args.no_time:
        command.append("--no-time")
    command.extend(["--cpu", args.cpu])
    manifest = dict(schema="gaul-core-k6-v1", host=args.host, platform=platform.platform(),
                    cpu=args.cpu, revision=args.revision, candidate_revision=args.candidate_revision or args.revision,
                    reference=spec["version"], reference_sha256=spec_hash(),
                    policy=spec["timing"], control=builds[0], candidate=builds[1],
                    reproduce=command)
    dump(out/"manifest.json", manifest)
    n = spec["n"]
    controls = {}
    for seed in spec["seeds"]:
        original_counts = counters(control, seed, n, "")
        for phase, row in original_counts.items():
            for field, value in ref["counts"][seed, phase].items():
                if field in row:
                    require(row[field] == value, f"K3 control mismatch {phase} {field}")
        require(not count_diff(original_counts, ref, seed), "K3 control mismatch")
        for case in POLICIES.values():
            rows = events(control, seed, n, case, "")
            confirm_stream(rows, ref, case, seed, n)
            controls[case, seed] = rows
    results, samples, log, traces = {}, [], [], []
    expected = dict(lookup="id_calls", shift="shifts", evaluation="calls", stability="id")
    for mode in MODES if args.prove else ["clean"]:
        print(mode, flush=True)
        findings = []
        for seed in spec["seeds"]:
            if mode in ("clean", "replay", "lookup", "shift"):
                actual = counters(candidate, seed, n, mode)
                diff = count_diff(actual, ref, seed)
                if diff:
                    findings.append(dict(seed=seed, **diff))
                for phase, row in actual.items():
                    log.append(dict(mode=mode, seed=seed, **{k: v for k,v in row.items() if k != "ms"}))
            cases = POLICIES.values() if mode in ("clean", "replay") else (
                ["onemax"] if mode in ("evaluation", "stability") else [])
            for case in cases:
                rows = events(candidate, seed, n, case, mode)
                original = controls[case, seed]
                diff = first(original, rows)
                traces.append(dict(mode=mode, case=case, seed=seed, n=n, events=len(rows),
                                   calls=rows[-1][8], reference=ref["events"][case, seed]["sha256"],
                                   candidate=sha(encode(rows))))
                if diff:
                    findings.append(dict(seed=seed, case=case, expected_calls=int(original[-1][8]),
                                         actual_calls=int(rows[-1][8]), **diff))
        result = dict(status="regression" if findings else "pass", findings=findings)
        if mode in ("clean", "replay", "slow") and not args.no_time and not findings:
            result.update(timing((control,candidate), spec, ref, mode, samples, out))
        if mode == "slow" and args.no_time:
            result["status"] = "skipped"
        if mode in expected:
            result["detected"] = len(findings) == len(spec["seeds"]) and all(
                f["field"] == expected[mode] for f in findings)
            if mode == "evaluation":
                result["detected"] &= all(f["actual_calls"] == f["expected_calls"]+1 for f in findings)
            if mode == "stability":
                result["detected"] &= all(f["generation"] == "1" and f["event"] == "member"
                                          and f["actual_calls"] == f["expected_calls"] for f in findings)
        results[mode] = result
    write(out/"counters.csv", log)
    write(out/"trace.csv", traces)
    status = results["clean"]["status"]
    if args.prove:
        if not all(results[m]["detected"] for m in expected) or results["slow"]["status"] == "pass":
            status = "failed_proof"
        elif status == "pass" and results["replay"]["status"] != "pass":
            status = results["replay"]["status"]
        elif status == "pass" and results["slow"]["status"] == "inconclusive":
            status = "inconclusive"
    report = dict(status=status, timing="skipped" if args.no_time else "paired",
                  scope="fault injection" if args.prove else "candidate", results=results)
    dump(out/"result.json", report)
    lines = ["# K6 regression check", "", f"Overall outcome **{status}**", "",
             "| Scenario | Outcome | First difference or timing ratios |", "|---|---|---|"]
    summary = []
    for name, result in results.items():
        detail = ", ".join(f"{r['median_ratio']:.4f}" for r in result.get("series", []))
        if result["findings"]:
            f = result["findings"][0]
            detail = f"{f['field']} {f['expected']} → {f['actual']}"
        lines.append(f"| {name} | {result['status']} | {detail} |")
        summary.append(dict(scenario=name, status=result["status"], detail=detail))
    write(out/"summary.csv",summary)
    (out/"report.md").write_bytes(("\n".join(lines)+"\n").encode())
    sums = "".join(f"{digest(p)}  {p.name}\n" for p in sorted(out.iterdir()))
    (out/"SHA256SUMS").write_bytes(sums.encode())
    return 0 if status == "pass" else 2 if status == "inconclusive" else 1


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    for arg in ("control", "candidate", "out"):
        parser.add_argument(arg, type=Path)
    parser.add_argument("--host", choices=["gcc", "msvc"], required=True)
    parser.add_argument("--cpu", default=platform.processor() or platform.machine())
    parser.add_argument("--revision", required=True)
    parser.add_argument("--candidate-revision")
    parser.add_argument("--prove", action="store_true")
    parser.add_argument("--no-time", action="store_true")
    args = parser.parse_args()
    args.out.mkdir(parents=True)
    try:
        sys.exit(run(args))
    except (OSError, ValueError, KeyError, IndexError, StopIteration, subprocess.SubprocessError) as error:
        dump(args.out/"result.json", dict(status="incompatible", reason=str(error)))
        print(f"Input or execution error: {error}", file=sys.stderr)
        sys.exit(3)
