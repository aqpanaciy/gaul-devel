"""Run the frozen example pilot on Linux in a fresh directory."""
import argparse
import csv
import hashlib
import json
import os
from pathlib import Path
import platform
import re
import shutil
import subprocess
import sys

DRIFT = ("polynomial_ga", "polynomial_moga", "polynomial_sa")

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
CONFIG = json.loads((HERE / "config.json").read_bytes())


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def generate(name, directory, prefix, *, historical=True):
    source = (ROOT / "examples" / (name+".c")).read_text(encoding="latin1")
    cfg = next(c for c in CONFIG["configurations"].values() if c["source"] == name)
    objective = {"onemax": "onemax_score", "onemax_mt19937": "score",
                 "royalroad": "royalroad_score", "polynomial": "polynomial_score"}
    key = name if name.startswith("onemax") else name.split("_")[0]
    head, body = source.split("int main(")
    binary = key != "polynomial"
    packed = key.startswith("onemax") or name == "royalroad_bitstring"
    population = name not in ("polynomial_sa", "polynomial_simplex", "polynomial_sd")
    macros = f"""
#define OBJECTIVE {objective[key]}
#define BINARY {int(binary)}
#define PACKED {int(packed)}
#define POPULATION {int(population)}
#define DIM {cfg['dimension']}
#define CAP {CONFIG['cap']}
#include "observe.h"
"""
    body = body.replace(objective[key]+",", "observed,")
    if "observed," not in body:
        raise ValueError(name)
    if name == "onemax_mt19937":
        body = body.replace("12345678u", 'atoi(getenv("TRIAL_SEED"))')
    else:
        body, changes = re.subn(r"random_seed\(\w+\);", 'random_seed(atoi(getenv("TRIAL_SEED")));', body)
        if changes != 1:
            raise ValueError(name)
    if name == "polynomial_de":
        body = body.replace("while ( strategy", 'i = atoi(getenv("STRATEGY"));\n  while ( strategy')
    if name == "polynomial_sd":
        head = head.replace("double polynomial_analytical_gradient(", "static int gradient_calls;\ndouble polynomial_analytical_gradient(")
        head = re.sub(r"(double polynomial_analytical_gradient\([^{]+\{)", r"\1\n  ++gradient_calls;", head)
    if historical and name in DRIFT:
        setter = "ga_population_set_sa_parameters" if name.endswith("_sa") else "ga_population_set_parameters"
        body = body.replace(setter+"(", """
  if (atoi(getenv("RANGE_CONTROL"))) {
    ga_population_set_allele_min_double(pop, 0.0);
    ga_population_set_allele_max_double(pop, 2.0);
  }
  """ + setter+"(", 1)
    # The second MOGA block repeats the first with an advanced RNG.
    # Run each DE strategy in isolation from the requested seed.
    end = "gradients = gradient_calls; " if name == "polynomial_sd" else ""
    end += "finish_trial(pop); ga_extinction(pop);"
    if name in ("polynomial_moga", "polynomial_de"):
        end += " exit(EXIT_SUCCESS);"
    body = body.replace("ga_extinction(pop);", end, 1)
    body = body.replace("pop = ga_genesis", "begin_trial();\n  pop = ga_genesis", 1)
    for required in ("begin_trial();", "finish_trial(pop);", "TRIAL_SEED"):
        if required not in body:
            raise ValueError(f"{name}: missing instrumentation {required}")
    if name == "polynomial_de" and "STRATEGY" not in body:
        raise ValueError("DE selector missing")
    if name == "polynomial_sd" and "++gradient_calls" not in head:
        raise ValueError("Gradient counter missing")
    unit = directory / (name+".c")
    unit.write_text(head + macros + "int main(" + body)
    subprocess.run(["gcc", "-O3", "-DNDEBUG", "-I"+str(prefix/"include"), "-I"+str(HERE),
                    unit, "-L"+str(prefix/"lib"), "-lgaul", "-lm", "-o", directory/name], check=True)


def trial(work, prefix, cfg, seed):
    goals = [cfg["target"]]*3
    if cfg["source"].startswith("polynomial"):
        goals = [-v for v in reversed(CONFIG["thresholds"])]
    env = dict(os.environ, LD_LIBRARY_PATH=str(prefix/"lib"), TRIAL_SEED=str(seed),
               RANGE_CONTROL=str(cfg.get("control", 0)),
               STRATEGY=str(cfg.get("index", 0)), GA_NUM_THREADS="1",
               GOAL=str(goals[0]), MEDIUM=str(goals[1]), LOOSE=str(goals[2]))
    env.pop("GAUL_EXAMPLE_SMOKE", None)
    data = work/"trial.csv"
    data.unlink(missing_ok=True)
    subprocess.run([work/cfg["source"]], env=env, cwd=work, stdout=subprocess.DEVNULL,
                   check=True, timeout=120)
    rows = list(csv.reader(data.read_text().splitlines()))
    if rows[-1][0] != "end" or rows[-2][1] != rows[-1][1]:
        raise ValueError("Incomplete trial")
    return rows[:-1], rows[-1][1:]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("prefix", type=Path)
    parser.add_argument("out", type=Path)
    parser.add_argument("--sample", action="store_true", help="repeat the first seed of each configuration")
    parser.add_argument("--release-1852", action="store_true",
                        help="measure the corrected examples without legacy range controls")
    args = parser.parse_args()
    out, prefix = args.out.resolve(), args.prefix.resolve()
    out.mkdir(parents=True)
    work = out/"work"
    work.mkdir()
    configs = CONFIG["configurations"].copy()
    expected = json.loads((HERE/"sources.json").read_bytes())
    controls = [] if args.release_1852 else list(DRIFT)
    if args.release_1852:
        release = json.loads((HERE/"release-1852.json").read_bytes())
        header = (prefix/"include/gaul/gaul_config.h").read_text()
        if '#define GA_VERSION_STRING "0.1852-0"' not in header.splitlines():
            raise ValueError("Expected a 0.1852-0 installation")
        expected.update(release["sha256"])
        for name in DRIFT:
            configs[name] = dict(configs[name], bounds=[0, 2], repair="periodic",
                                 seed_callback="ga_seed_double_random")
        config = dict(CONFIG, profile=release["profile"], source=release["source"],
                      configurations=configs)
        (out/"config.json").write_text(json.dumps(config, indent=2)+"\n")
        shutil.copy(HERE/"release-1852.json", out)
    else:
        config = CONFIG
        shutil.copy(HERE/"config.json", out)
        for name in controls:
            configs[name+"_range"] = dict(configs[name], control=1)
    names = sorted({c["source"] for c in configs.values()})
    inputs = [ROOT/"examples"/(n+".c") for n in names]
    if args.release_1852:
        inputs.append(ROOT/"examples/polynomial_bounds.h")
    hashes = {str(f.relative_to(ROOT)): digest(f) for f in inputs}
    if hashes != expected:
        raise ValueError("The pilot requires unmodified examples at " + config["source"])
    if args.release_1852:
        shutil.copy(ROOT/"examples/polynomial_bounds.h", work)
    for name in names:
        generate(name, work, prefix, historical=not args.release_1852)
    seeds = CONFIG["seeds"][:1] if args.sample else CONFIG["seeds"]
    for file in ("observe.h", "pilot.py", "sources.json", "summary.py"):
        shutil.copy(HERE/file, out)
    manifest = dict(schema=1, source=config["source"], host=platform.platform(),
                    cpu=next(s.split(":")[1].strip() for s in Path("/proc/cpuinfo").read_text().splitlines()
                             if s.startswith("model name")),
                    os=Path("/etc/os-release").read_text().splitlines()[0],
                    gcc=subprocess.check_output(["gcc", "--version"], text=True).splitlines()[0],
                    flags="-O3 -DNDEBUG", threads=1, python=sys.version, seeds=seeds,
                    warmup=CONFIG["warmup"], repetitions=1, clock="CLOCK_MONOTONIC",
                    command="python3 tests/benchmark/pilot.py PREFIX OUT"
                    + (" --release-1852" if args.release_1852 else "")
                    + (" --sample" if args.sample else ""),
                    sha256=hashes,
                    library_sha256=digest(prefix/"lib/libgaul.so"),
                    range_controls=controls, range_endpoints=[0, 2],
                    config_sha256=digest(out/"config.json"))
    if args.release_1852:
        manifest["client_sha256"] = {f.name: digest(f) for f in sorted(work.glob("*.c"))}
        manifest["tools_sha256"] = {f: digest(HERE/f) for f in
                                    ("config.json", "sources.json", "release-1852.json",
                                     "pilot.py", "observe.h", "summary.py")}
    (out/"manifest.json").write_text(json.dumps(manifest, indent=2)+"\n")
    with (out/"runs.csv").open("w") as runs, (out/"trace.csv").open("w") as trace:
        rw, tw = [csv.writer(f, lineterminator="\n") for f in (runs, trace)]
        rw.writerow("configuration seed status evaluations first_hit hit_1e_4 hit_1e_2 gradients seconds size diversity nonfinite first_bad extreme best error".split())
        tw.writerow("configuration seed evaluations best genome".split())
        for name, cfg in configs.items():
            trial(work, prefix, cfg, CONFIG["warmup"])
            for seed in seeds:
                rows, end = trial(work, prefix, cfg, seed)
                best = float(rows[-1][2])
                err = max(0, max(0, cfg["target"])-best)
                status = "target" if int(end[1]) else "budget" if not end[6] else "limit"
                if int(end[8]):
                    status = "nonfinite"
                if cfg["target"] > 0:
                    end[2:4] = ["", ""]
                if name != "polynomial_sd":
                    end[4] = ""
                rw.writerow([name, seed, status, *end, best, err])
                tw.writerows([name, seed, *row[1:]] for row in rows)
            print(name, len(seeds), flush=True)


if __name__ == "__main__":
    main()
