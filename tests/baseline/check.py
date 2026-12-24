"""Compare a captured directory to the named 0.1851-0 baseline."""
import argparse
import hashlib
import re
import subprocess
from collections import Counter
from pathlib import Path


def sha(data):
    return hashlib.sha256(data).hexdigest()


def rank_fingerprints(lines):
    result = {}
    # Preserve the ID contract separately from the cost of the old algorithm.
    for line in lines:
        mode, n, keep, levels, duplicates, calls, ids = line.split(" ", 6)
        key = f"{mode}/{n}/{keep}/{levels}"
        if key in result or sorted(map(int, ids.split())) != list(range(int(n))):
            raise ValueError("Invalid rank permutation " + key)
        result[key] = sha(ids.encode())
        result[key + "/duplicates"] = duplicates
        result[key + "/calls"] = calls
    return result


def fingerprints(folder):
    result = {}
    for path in sorted(folder.glob("*.txt")):
        if path.name == "sort.txt":
            result.update(rank_fingerprints(path.read_text().splitlines()))
        else:
            result[path.name] = sha(path.read_bytes())
    for name in ("original", "resumed", "verified"):
        path = folder / (name + ".dat")
        if path.exists():
            data = path.read_bytes()
            magic = b"FORMAT: GAUL POPULATION 004"
            if not data.startswith(magic):
                raise ValueError("Invalid format " + name)
            # ga_io.c writes a 64-byte version/build date between the tag and data.
            result[path.name] = sha(data[len(magic) + 64:])
    return result


def compare_headers(target, reference, candidate, expected, actual, local=False, restarts=False, history=False,
                    convergence=False, replacement=False, lists=False, trees=False):
    """Apply the reviewed 0.1852 header changes to a verified 0.1851 capture."""
    windows = target.startswith(("msvc-", "mingw-"))
    exports = "gaul.dll.txt" if windows else "libgaul.so.txt"
    for key in ("headers.txt", "layout.txt", "declarations.txt", exports):
        data = (reference / key).read_bytes()
        if sha(data) != expected[key]:
            raise SystemExit("Incorrect 0.1851 reference for " + key)
        lines = data.decode().splitlines()
        if key == "headers.txt" and target == "autotools":
            lines.append("gaul/ga_search.h")
        if key == exports:
            suffix = "" if windows else " T"
            lines.extend(name + suffix for name in ("ga_aco_tsp", "ga_aco_tsp_defaults"))
            lines.extend("ga_pso_" + name + suffix for name in
                         ("defaults", "create", "destroy", "step", "run", "get_result"))
            if local:
                lines.extend(name + suffix for name in ("ga_local_create", "ga_local_run",
                             "ga_local_get_result", "ga_local_destroy", "ga_pso_refine"))
            if restarts:
                lines.extend(name + suffix for name in ("ga_pso_set_restart_limits",
                                                        "ga_pso_get_jump_counts"))
            if history:
                lines.extend(name + suffix for name in ("ga_fitness_history_record", "ga_fitness_history_reset"))
            if convergence:
                lines.append("ga_population_convergence" + suffix)
            if replacement:
                lines.extend(name + suffix for name in ("ga_replace_worst", "ga_replace_random"))
            if lists:
                lines.extend(name + suffix for name in (
                    "ga_list_population_new", "ga_list_insert", "ga_list_remove", "ga_list_swap",
                    "ga_list_crossover", "ga_mutate_list_swap", "ga_crossover_list_singlepoints",
                    "ga_list_entity_write", "ga_list_entity_read", "ga_list_population_write",
                    "ga_list_population_read"))
            if trees:
                lines.extend(name + suffix for name in (
                    "ga_tree_population_new", "ga_tree_set", "ga_tree_nodes", "ga_seed_tree",
                    "ga_mutate_tree_subtree", "ga_tree_crossover", "ga_crossover_tree_subtrees",
                    "ga_tree_entity_write", "ga_tree_entity_read", "ga_tree_population_write",
                    "ga_tree_population_read"))
        if key == "layout.txt":
            if trees:
                width = 4 if target == "msvc-x86" else 8
                lines.extend(("ga_tree_node.value 0", f"ga_tree_node.left {width}",
                              f"ga_tree_node.right {width+4}", f"ga_tree_node {width+8}",
                              "ga_tree_limit.max_nodes 0", "ga_tree_limit.max_depth 4", "ga_tree_limit 8",
                              "ga_tree_config.values 0", f"ga_tree_config.limits {5*width+8}",
                              f"ga_tree_config.generate {6*width+8}", f"ga_tree_config {7*width+8}"))
            if lists:
                width = 4 if target == "msvc-x86" else 8
                for i, field in enumerate(("copy", "release", "encode", "decode", "userdata", "schema")):
                    lines.append(f"ga_list_config.{field} {i * width}")
                lines.extend((f"ga_list_config.max_bytes {5 * width + 4}", f"ga_list_config {5 * width + 8}"))
            if convergence:
                lines.extend(Path(__file__).with_name("convergence-layout.txt").read_text().splitlines())
                lines.extend(("ga_convergence_rule.userdata 28", "ga_convergence_rule 32")
                             if target == "msvc-x86" else
                             ("ga_convergence_rule.userdata 32", "ga_convergence_rule 40"))
            if history:
                lines.extend(Path(__file__).with_name("history-layout.txt").read_text().splitlines())
            if restarts:
                lines.extend(("GA_PSO_ELITE 2", "GA_PSO_JUMP 3"))
            if local:
                lines.extend(Path(__file__).with_name("local-layout.txt").read_text().splitlines())
            lines.extend(Path(__file__).with_name("aco-layout.txt").read_text().splitlines())
            lines.extend(Path(__file__).with_name("pso-layout.txt").read_text().splitlines())
        if key == "declarations.txt":
            # The baseline captures use non-MPI builds.
            mpi = re.compile(r"\bga_population_(send_by_mask|send_every|append_receive|"
                             r"new_receive|receive|send|send_all)\(")
            lines = [line for line in lines if not mpi.search(line)]
            if target.startswith("msvc-"):
                lines = [line.replace("__declspec (dllimport) typedef void (*log_func)",
                                      "typedef void (*log_func)") for line in lines]
            prefix = ""
            if target.startswith("msvc-"):
                prefix = "__declspec (dllimport) "
            elif windows:
                prefix = "__attribute__((dllimport)) "
            aco = Path(__file__).with_name("aco-declarations.txt").read_text()
            pso = Path(__file__).with_name("pso-declarations.txt").read_text()
            if local:
                pso += Path(__file__).with_name("local-declarations.txt").read_text()
            if restarts:
                pso = pso.replace("GA_PSO_PARTIAL }", "GA_PSO_PARTIAL, GA_PSO_ELITE, GA_PSO_JUMP }")
                pso += Path(__file__).with_name("restart-declarations.txt").read_text()
            if history:
                pso += Path(__file__).with_name("history-declarations.txt").read_text()
            if convergence:
                pso += Path(__file__).with_name("convergence-declarations.txt").read_text()
            if replacement:
                pso += Path(__file__).with_name("replacement-declarations.txt").read_text()
            if lists:
                pso += Path(__file__).with_name("list-declarations.txt").read_text()
            if trees:
                pso += Path(__file__).with_name("tree-declarations.txt").read_text()
            lines.extend((aco + pso).replace("GAULFUNC ", prefix).splitlines())
        # Moving prototypes and types changes their order. Keep multiplicity,
        # complete signatures, and every named field offset and enum value.
        expected[key] = Counter(lines)
        actual[key] = Counter((candidate / key).read_text().splitlines())


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("target")
    parser.add_argument("folder", type=Path)
    parser.add_argument("--sort-probe", action="store_true", help="run only the rank array client")
    parser.add_argument("--reference", type=Path,
                        help="compare 0.1852 headers against this original 0.1851 capture")
    parser.add_argument("--local-search", action="store_true",
                        help="include the 0.1853 local search API in the expected delta")
    parser.add_argument("--full-restarts", action="store_true",
                        help="include local search and Elite/Jump in the expected delta")
    parser.add_argument("--fitness-history", action="store_true",
                        help="include full restarts and online/offline history in the expected delta")
    parser.add_argument("--convergence", action="store_true",
                        help="include fitness history and population convergence in the expected delta")
    parser.add_argument("--replacement", action="store_true",
                        help="include convergence and the steady-state replacement operators")
    parser.add_argument("--list-chromosome", action="store_true",
                        help="include replacement and owned list chromosomes")
    parser.add_argument("--tree-chromosome", action="store_true",
                        help="include lists and ordered binary tree chromosomes")
    args = parser.parse_args()
    if args.tree_chromosome:
        args.list_chromosome = True
    if args.list_chromosome:
        args.replacement = True
    if args.replacement:
        args.convergence = True
    if args.convergence:
        args.fitness_history = True
    if args.fitness_history:
        args.full_restarts = True
    if args.full_restarts:
        args.local_search = True
    if args.local_search and (not args.reference or args.sort_probe):
        parser.error("--local-search requires a full --reference comparison")
    expected = {}
    for line in Path(__file__).with_name("expected.tsv").read_text().splitlines():
        targets, key, value = line.split("\t")
        if args.target in targets.split(","):
            expected[key] = value
    if not expected:
        parser.error("Unknown target " + args.target)
    if args.sort_probe:
        if args.reference or args.target == "slang":
            parser.error("Select a rank baseline without header comparison")
        expected = {key: value for key, value in expected.items() if "/" in key}
        data = subprocess.check_output([args.folder.resolve()], text=True, timeout=60)
        actual = rank_fingerprints(data.splitlines())
    else:
        actual = fingerprints(args.folder)
    if args.reference:
        if args.target == "slang":
            parser.error("S-Lang trajectories have no header inventory")
        compare_headers(args.target, args.reference, args.folder, expected, actual,
                        args.local_search, args.full_restarts, args.fitness_history, args.convergence,
                        args.replacement, args.list_chromosome, args.tree_chromosome)
    failures = 0
    for key in sorted(expected.keys() | actual.keys()):
        if expected.get(key) != actual.get(key):
            if isinstance(expected.get(key), Counter):
                print(key, "missing", expected[key] - actual[key],
                      "added", actual[key] - expected[key])
            else:
                print(key, "expected", expected.get(key), "got", actual.get(key))
            failures += 1
    if failures:
        raise SystemExit(1)
    print(args.target, len(expected), "checks passed")


if __name__ == "__main__":
    main()
