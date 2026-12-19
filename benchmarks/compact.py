"""Validate and compact a planned directory of gaul-trial-v1 results."""
import argparse
import csv
import json
import math
from pathlib import Path
import re

from multi.collect import table
from run import MATRIX, digest, file_hash, write_json
from series import name, plan, schedule

KEY = ("configuration", "instance", "seed", "replicate")
ENV = ("source", "compiler", "flags", "build", "cpu", "platform", "python",
       "threads", "warmups", "repeats", "timing", "limits", "worker_sha256",
       "library_sha256", "cli_sha256")
SCALAR = ("calls", "gradients", "status", "first_hit", "best", "error", "seconds",
          "size", "diversity", "peak_size", "peak_bytes", "failure", "worker_exit")
HITS = ("hit_1e_2", "hit_1e_4", "hit_1e_6")
SETS = ("archive", "survivors")
QUALITY = ("hv", "gd", "igd", "covered", "unique", "duplicate_fraction", "spread",
           "spread_1", "spread_2", "spread_3", "spread_4", "spread_5")
FIELDS = ("task", "method", *KEY, "objective", "budget", *SCALAR, *HITS,
          "initial", "elapsed", "inventory", "survivor_calls",
          *(f"{kind}_{k}" for kind in SETS for k in QUALITY))
FAILURES = {"callback", "nonfinite", "resource", "invalid", "worker", "extinction",
            "global_rng", "pso_result", "pso_create", "invalid_pool"}
TASKS = json.loads(MATRIX.read_bytes())["tasks"]
REFERENCES = {Path(filename).stem: sha for sha, filename in
              (line.split() for line in (MATRIX.parent/"zdt/SHA256SUMS").read_text().splitlines())}


def require(ok, message):
    if not ok:
        raise ValueError(message)


def checksum(value):
    return isinstance(value, str) and re.fullmatch("[0-9a-f]{64}", value)


def inventory(folder):
    files = sorted(p for p in folder.iterdir() if p.name != "SHA256SUMS")
    return "".join(f"{file_hash(p)}  {p.name}\n" for p in files)


def check_files(folder, required):
    require(required <= {p.name for p in folder.iterdir()}, f"missing files in {folder}")
    require((folder/"SHA256SUMS").read_text() == inventory(folder), f"checksum mismatch in {folder}")


def rows(path, fields, key=None):
    with path.open(encoding="utf-8", newline="") as stream:
        reader = csv.DictReader(stream)
        header = reader.fieldnames or []
        require(len(header) == len(set(header)) and set(fields) <= set(header), f"schema in {path}")
        for row in reader:
            require(None not in row and None not in row.values(), f"row width in {path}")
            if key:
                require(all(row[k] == key[k] for k in KEY), f"trial key in {path}")
            yield row


def verify_config(config, task, n, method, budget):
    zdt = task.startswith("zdt")
    algorithm = "moga" if zdt else method
    expected = dict(task=task, dimension=n, budget=budget, version=1, population=100,
                    stop="fixed", prng="builtin", algorithm=algorithm)
    if TASKS[task]["group"] == "binary":
        expected.update(representation="bitstring", survival="parents_die",
                        crossover=["doublepoints", .9], mutation=["singlepoint", .1])
    else:
        expected.update(representation="double", bounds=TASKS[task]["bounds"],
                        targets=[] if zdt else [.01, .0001, .000001])
    if zdt:
        expected.update(survival=method, reference_version=1, reference_sha256=REFERENCES[task])
    if method == "de":
        expected.update(strategy="rand/1/bin-v2", weight=.8, crossover_probability=.9)
    if method == "pso":
        expected.update(profile="classic")
    require(all(config[k] == v for k, v in expected.items()), f"incompatible configuration {task}")
    return f"{task}-{algorithm}-v1-" + digest(json.dumps(config, sort_keys=True).encode())


def check_trace(folder, row):
    initial = []
    checkpoints = []
    hits = {}
    last = None
    for event in rows(folder/"trace.csv", (*KEY, "event", "calls", "population_sha256", "best"), row):
        calls = int(event["calls"])
        require(0 <= calls <= int(row["calls"]), f"trace budget in {folder}")
        if event["event"] == "initial":
            initial.append(event["population_sha256"])
        if event["event"] == "checkpoint":
            checkpoints.append(calls)
        if event["event"] == "improvement":
            value = float(event["best"])
            if "hit_1e_6" in row:
                for field, threshold in zip(HITS, (.01, .0001, .000001)):
                    if abs(value) <= threshold:
                        hits.setdefault(field, event["calls"])
            elif value == int(row["instance"]):
                hits.setdefault("first_hit", event["calls"])
        last = event
    require(last and last["event"] == row["status"] and last["calls"] == row["calls"],
            f"terminal event in {folder}")
    if row["status"] == "budget":
        require(checkpoints == sorted(c for c in {1, 100, 1000, 10000, calls} if c <= calls),
                f"checkpoints in {folder}")
        require(len(initial) == 1 and checksum(initial[0]), f"initial population in {folder}")
        require(last["best"] == row["best"], f"final score in {folder}")
        for field in HITS if "hit_1e_6" in row else ("first_hit",):
            require(row[field] == hits.get(field, ""), f"{field} in {folder}")
    return initial[0] if initial else ""


def front_metrics(folder, row, config):
    for point in rows(folder/"front.csv", (*KEY, "calls", "kind", "member_id", "f1", "f2",
                                          "multiplicity", "reference_version", "reference_sha256"), row):
        require(point["kind"] in SETS and 0 < int(point["calls"]) <= int(row["calls"])
                and point["reference_version"] == "1"
                and point["reference_sha256"] == config["reference_sha256"]
                and int(point["multiplicity"]) > 0
                and all(math.isfinite(float(point[k])) for k in ("f1", "f2")), f"front in {folder}")
    seen = set()
    for m in rows(folder/"summary.csv", (*KEY, "calls", "kind", *QUALITY[:7], "status"), row):
        if m["calls"] != row["calls"]:
            continue
        kind = m["kind"]
        require(kind in SETS and kind not in seen and m["status"] == row["status"],
                f"front summary in {folder}")
        seen.add(kind)
        for k in QUALITY:
            row[f"{kind}_{k}"] = m.get(k, "")
    require(seen == set(SETS), f"incomplete fronts in {folder}")


def trial(folder, key, elapsed, meta):
    task, n, method, seed = key
    zdt = task.startswith("zdt")
    needed = {"manifest.json", "runs.csv", "trace.csv", "summary.csv", "report.md"}
    check_files(folder, needed | ({"front.csv"} if zdt else set()))
    m = json.loads((folder/"manifest.json").read_bytes())
    grid = meta["plan"]
    require(m["schema"] == "gaul-trial-v1" and m["matrix_sha256"] == grid["matrix_sha256"]
            and m["seed"] == seed and m["seed_sha256"] == digest(f"{seed}\n".encode())
            and m["threads"] == m["repeats"] == 1, f"manifest in {folder}")
    env = {k: m[k] for k in ENV}
    require(meta.setdefault("environment", env) == env, f"mixed builds or environments in {folder}")
    if zdt:
        require(meta.setdefault("analysis", m["analysis"]) == m["analysis"], "mixed ZDT analysis")
    config = m["configuration"]
    cid = verify_config(config, task, n, method, grid["budget"])
    require(cid.endswith("-"+m["configuration_sha256"]) and checksum(m["configuration_sha256"]),
            f"configuration digest in {folder}")
    meta["configurations"][cid] = config
    extra = HITS if TASKS[task]["group"] == "real" else ()
    row, = rows(folder/"runs.csv", (*KEY, "objective", "budget", *SCALAR, *extra))
    require(row["configuration"] == cid and int(elapsed["exit"]) == int(row["status"] != "budget"),
            f"configuration or exit in {folder}")
    if zdt:
        front_metrics(folder, row, config)
    row.update(task=task, method=method, initial=check_trace(folder, row),
               elapsed=elapsed["seconds"], inventory=file_hash(folder/"SHA256SUMS"))
    return {k: row.get(k, "") for k in FIELDS}


def validate(meta, data):
    grid = meta["plan"]
    require(grid == plan(grid["profile"]), "incompatible plan or seeds")
    if "concurrency" in meta:
        require(isinstance(meta["concurrency"], dict), "invalid Research concurrency")
        jobs = meta["concurrency"].get("jobs")
        require(grid["profile"] == "research" and type(jobs) is int and jobs > 0,
                "invalid Research concurrency")
    env = meta["environment"]
    require(all(k in env for k in ENV) and env["threads"] == env["repeats"] == 1
            and all(checksum(env[k]) for k in ENV if k.endswith("_sha256")), "build metadata")
    configs = meta["configurations"]
    expected = set(schedule(grid))
    seen = {}
    for r in data:
        task, n, method = r["task"], int(r["instance"]), r["method"]
        key = task, n, method, int(r["seed"])
        require(key in expected and r["replicate"] == "0", f"duplicate or unplanned {key}")
        expected.remove(key)
        cid = r["configuration"]
        require(cid in configs and cid == verify_config(configs[cid], task, n, method, grid["budget"])
                and seen.setdefault(key[:3], cid) == cid, f"mixed configurations {key}")
        require(r["objective"] == task+"-v1" and int(r["budget"]) == grid["budget"]
                and checksum(r["inventory"]), f"version or budget {key}")
        validate_run(r)
    require(not expected and set(configs) == set(seen.values()), f"incomplete series ({len(expected)} missing)")


def validate_run(r):
    calls, n = int(r["calls"]), int(r["instance"])
    require(0 <= calls <= int(r["budget"]) and int(r["gradients"]) == 0, "invalid evaluation count")
    require(0 <= float(r["seconds"]) <= float(r["elapsed"]) < math.inf, "invalid elapsed time")
    if r["status"] in FAILURES:
        require(r["failure"] == r["status"], "missing failure reason")
        return
    require(r["status"] == "budget" and calls == int(r["budget"]) and not r["failure"]
            and r["worker_exit"] == "0" and checksum(r["initial"]), "invalid fixed-cost result")
    require(0 <= float(r["diversity"]) <= 1 and 0 < int(r["size"]) <= int(r["peak_size"]) <= 10000
            and 0 < int(r["peak_bytes"]) <= 2**30, "invalid population or resource usage")
    if r["task"].startswith("zdt"):
        require(not any(r[k] for k in ("first_hit", "best", "error", *HITS))
                and 0 < int(r["survivor_calls"]) <= calls, "invalid ZDT semantics")
        for kind in SETS:
            metrics = {k: r[f"{kind}_{k}"] for k in QUALITY}
            require(all(0 <= float(v) < math.inf for k, v in metrics.items()
                        if v or not k.startswith("spread")) and int(metrics["unique"]) > 0
                    and float(metrics["duplicate_fraction"]) < 1
                    and int(metrics["covered"]) <= (5 if r["task"] == "zdt3" else 1), "front metrics")
        return
    error, best = float(r["error"]), float(r["best"])
    require(math.isfinite(error) and error >= 0, "invalid error")
    if r["task"] in ("onemax", "leadingones", "royalroad8", "trap5"):
        require(0 <= best <= n and best.is_integer() and error == n-best and
                bool(r["first_hit"]) == (error == 0), "invalid binary score")
    else:
        require(error == abs(best) and r["first_hit"] == r["hit_1e_6"], "invalid real score")
        previous = 0
        for k, target in zip(HITS, (1e-2, 1e-4, 1e-6)):
            hit = int(r[k]) if r[k] else calls+1
            require(1 <= hit <= calls+1 and previous <= hit and (hit <= calls) == (error <= target)
                    and (not r[k] or hit <= calls), "inconsistent target hit")
            previous = hit
    require(not r["first_hit"] or 1 <= int(r["first_hit"]) <= calls, "first hit outside budget")


def compact(folder, out):
    grid = json.loads((folder/"plan.json").read_bytes())
    require(grid == plan(grid["profile"]), "incompatible plan")
    meta = dict(plan=grid, configurations={})
    if (folder/"concurrency.json").exists():
        meta["concurrency"] = json.loads((folder/"concurrency.json").read_bytes())
    expected = [name(key) for key in schedule(grid)]
    require(set(expected) == {p.name for p in folder.iterdir() if p.is_dir()}, "unexpected trial set")
    times = list(rows(folder/"elapsed.csv", ("trial", "seconds", "exit")))
    require([r["trial"] for r in times] == expected, "missing, reordered or duplicate timings")
    data = []
    for key, elapsed in zip(schedule(grid), times):
        try:
            data.append(trial(folder/name(key), key, elapsed, meta))
        except (ValueError, KeyError) as exc:
            raise ValueError(f"{name(key)}: {exc}") from exc
    validate(meta, data)
    out.mkdir(parents=True, exist_ok=False)
    write_json(out/"manifest.json", meta)
    table(out/"runs.csv", data)
    (out/"SHA256SUMS").write_bytes(inventory(out).encode())


def load(folder):
    check_files(folder, {"manifest.json", "runs.csv"})
    meta = json.loads((folder/"manifest.json").read_bytes())
    data = list(rows(folder/"runs.csv", FIELDS))
    validate(meta, data)
    return meta, data


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path)
    parser.add_argument("out", type=Path)
    args = parser.parse_args()
    compact(args.folder, args.out)
