"""Build, test, install and exercise GAUL from a fresh directory."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import struct
import subprocess
import sys
import xml.etree.ElementTree as ET


def run(*args, cwd=None, env=None):
    command = list(map(str, args))
    print("+", *command, flush=True)
    with (reports / "commands.log").open("ab") as log:
        log.write((" ".join(command) + "\n").encode())
        log.flush()
        result = subprocess.run(command, cwd=cwd, env=env, stdout=log, stderr=subprocess.STDOUT)
    if result.returncode:
        print((reports / "commands.log").read_bytes()[-5000:].decode(errors="replace"))
        result.check_returncode()


def require_tests(report, required):
    # A filtered CTest run can succeed even when a required test disappeared.
    cases = ET.parse(report).findall(".//testcase")
    passed = {case.get("name") for case in cases
              if case.get("status") == "run" and not any(
                  case.find(tag) is not None for tag in ("failure", "error", "skipped"))}
    missing = required - passed
    if missing:
        raise SystemExit(f"{report.name}: missing or unsuccessful tests: {sorted(missing)}")


def check_tests():
    cases = ET.parse(reports / "ctest.xml").findall(".//testcase")
    skipped = {case.get("name") for case in cases if case.find("skipped") is not None}
    expected = {"struggle_mp", "struggle_mpi", "struggle5_mp", "struggle5_mpi",
                "struggle5_forked"}
    if args.backend in mpi_backends:
        expected.remove("struggle_mpi")
    parallel = set()
    if os.name == "nt" or args.backend == "off":
        expected.update({"struggle_threaded", "struggle5_threaded",
                         "struggle_forked", "wildfire_forked"})
    else:
        parallel.update({"fork_1", "fork_2"})
        if args.backend == "openmp":
            expected.update({"struggle_threaded", "struggle5_threaded"})
            parallel.update({"openmp_1", "openmp_2"})
        else:
            parallel.update({"pthreads_1", "pthreads_2"})
    print(len(cases), "checks, skipped:", sorted(skipped), flush=True)
    names = {case.get("name") for case in cases}
    if (len(names) != 61 + len(parallel) or not parallel <= names or skipped != expected
            or not {"struggle_mpi", "onemax_mt19937", "pso_sphere", "pso_fit", "pso_hybrid",
                    "mitchell", "dejong", "list_sequence", "tree_expression", "rank_arrays", "polynomial_bounds"} <= names):
        raise SystemExit("Unexpected CTest coverage or skips")
    (results,) = (build / "reports").rglob("results.json")
    rows = json.loads(results.read_text())
    allowed = [] if args.backend == "slang" else ["test_slang"]
    expected_passes = 16 if args.backend == "slang" else 14
    if (sum(row["status"] == "PASS" for row in rows) != expected_passes or
            [row["name"] for row in rows if row["status"] == "SKIP"] != allowed):
        raise SystemExit("Unexpected regression coverage")


def check_windows_package(prefix):
    dll = prefix / "bin/gaul.dll"
    image = dll.read_bytes()
    pe = struct.unpack_from("<I", image, 0x3c)[0]
    machine = struct.unpack_from("<H", image, pe + 4)[0]
    expected = 0x14c if args.package == "win32" else 0x8664
    if image[pe:pe + 4] != b"PE\0\0" or machine != expected:
        raise SystemExit(f"Wrong PE architecture for {args.package}: {machine:#x}")
    mingw = args.package == "win64-mingw"
    implib = prefix / "lib" / ("libgaul.dll.a" if mingw else "gaul.lib")
    if not implib.is_file() or not implib.stat().st_size:
        raise SystemExit(f"Missing import library: {implib}")
    if mingw:
        # Inspect the actual installed DLL, including accidental compiler runtimes.
        info = subprocess.check_output(["objdump", "-p", dll], text=True)
        imports = {s.lower() for s in re.findall(r"DLL Name:\s*(\S+)", info)}
        (reports / "gaul-imports.txt").write_text("\n".join(sorted(imports)) + "\n")
        if not imports or imports - {"kernel32.dll", "msvcrt.dll"}:
            raise SystemExit(f"Review MinGW runtime dependencies: {sorted(imports)}")


def package(prefix):
    version = re.search(r"^AC_INIT\(gaul-devel, ([^,]+),", (src / "configure.in").read_text(
        encoding="latin1"), re.M).group(1)
    tag = os.getenv("GITHUB_REF", "")
    if tag.startswith("refs/tags/") and tag != "refs/tags/v" + version:
        raise SystemExit("Tag does not match configure.in")
    name = f"gaul-{version}-{args.package}"
    archive = Path(shutil.make_archive(str(out / name), "zip" if os.name == "nt" else "gztar",
                                       root_dir=prefix))
    digest = hashlib.sha256(archive.read_bytes()).hexdigest()
    (out / (archive.name + ".sha256")).write_text(f"{digest}  {archive.name}\n")
    restored = out / "restored package"
    shutil.unpack_archive(archive, restored)
    if os.name == "nt":
        check_windows_package(restored)
    docs = restored / "share/doc/GAUL"
    for path in ("README.md", "INSTALL", "LatestChanges", "AUTHORS", "COPYING",
                 "docs/mt19937.md", "docs/prng-pilot.md", "tests/README",
                 "docs/aco-api.md", "docs/public-api.md", "docs/pso-api.md",
                 "docs/classic-examples.md", "examples/mitchell.c", "examples/dejong.c", "examples/list_sequence.c", "examples/tree_expression.c",
                 "examples/onemax.c", "examples/onemax_mt19937.c",
                 "examples/pso_sphere.c", "examples/pso_fit.c", "examples/pso_hybrid.c"):
        if (docs / path).read_bytes() != (src / path).read_bytes():
            raise SystemExit(f"Incorrect packaged file: {path}")
    if (restored / "share/licenses/GAUL/COPYING").read_bytes() != (src / "COPYING").read_bytes():
        raise SystemExit("Incorrect packaged license")
    headers = ["gaul_config.h"]
    if os.name == "nt":
        headers.append("gaul_config_win.h")
    for name in headers:
        header = (restored / "include/gaul" / name).read_text(encoding="latin1")
        if f'#define GA_VERSION_STRING "{version}"' not in header.splitlines():
            raise SystemExit(f"Installed {name} does not match configure.in")
    suffix = ".exe" if os.name == "nt" else ""
    run(restored / "bin" / ("gaul_diagnostics" + suffix), cwd=reports, env=runtime)
    demo = out / "examples"
    run("cmake", "-S", docs / "examples", "-B", demo, *options,
        "-DGAUL_EXPECTED_VERSION=" + version.replace("-", "."))
    run("cmake", "--build", demo, "--parallel", "2")
    for example in ("mitchell", "dejong", "list_sequence", "tree_expression", "onemax", "onemax_mt19937", "pso_sphere", "pso_fit", "pso_hybrid"):
        run(sys.executable, src / "tests/run_example.py", demo / (example + suffix), env=runtime)
    return restored


def consumer(prefix):
    # Compile a new user project against the relocated installation.
    project = out / "user"
    shutil.copytree(src / "tests/consumer", project)
    shutil.copy(src / "examples/saveload.c", project)
    with (project / "CMakeLists.txt").open("a") as cmake:
        cmake.write("\nadd_executable(saveload saveload.c)\n"
                    "target_link_libraries(saveload PRIVATE GAUL::gaul)\n")
    client = out / "client"
    run("cmake", "-S", project, "-B", client, *options, f"-DCMAKE_PREFIX_PATH={prefix}",
        "-DCMAKE_FIND_USE_PACKAGE_REGISTRY=OFF")
    run("cmake", "--build", client, "--parallel", "2")
    if os.name == "nt" and (client / "gaul.dll").read_bytes() != (prefix / "bin/gaul.dll").read_bytes():
        raise SystemExit("Client DLL differs from installed GAUL")
    run(shutil.which("ctest"), "--test-dir", client, "--output-on-failure", "--no-tests=error",
        "--output-junit", reports / "consumer.xml", env=runtime)
    require_tests(reports / "consumer.xml", {"tree_chromosome", "list_chromosome", "replacement", "convergence", "fitness_history", "pso_client",
                                             "pso_profiles", "pso_regression", "pso_restart", "pso_context", "local_search"})
    exe = client / ("saveload.exe" if os.name == "nt" else "saveload")
    original = reports / "original.dat"
    run(exe, "-n", "2", "-o", original, cwd=reports, env=runtime)
    saved = original.read_bytes()
    if not saved:
        raise SystemExit("Empty population")
    working = reports / "working.dat"
    shutil.copy(original, working)
    resumed = reports / "resumed.dat"
    run(exe, "-n", "1", "-i", working, "-o", resumed, cwd=reports, env=runtime)
    if (original.read_bytes() != saved or working.read_bytes() != saved or
            not resumed.stat().st_size or resumed.read_bytes() == saved):
        raise SystemExit("Population did not advance or input was modified")
    run(exe, "-n", "1", "-i", resumed, "-o", reports / "verified.dat", cwd=reports, env=runtime)


def mpi_tools(backend, prefix):
    if prefix:
        names = [str(prefix.resolve() / "bin" / tool) for tool in ("mpicc", "mpiexec")]
    else:
        # Preserve the MPICH preference of the original --backend mpi.
        suffix = "mpich" if backend == "mpi" else backend
        names = [f"mpicc.{suffix}", f"mpiexec.{suffix}"]
        if backend == "mpi" and not all(map(shutil.which, names)):
            names = ["mpicc", "mpiexec"]
    for name in names:
        path = shutil.which(name)
        if not path:
            parser.error(f"--backend {backend} requires {name}")
        yield path


mpi_backends = ("mpi", "mpich", "openmpi")
backends = {
    "default": [],
    "off": ["-DGAUL_PTHREADS=OFF", "-DGAUL_FORK=OFF"],
    "openmp": ["-DGAUL_PTHREADS=OFF", "-DGAUL_OPENMP=ON"],
    **{name: ["-DGAUL_MPI=ON"] for name in mpi_backends},
    "slang": ["-DGAUL_SLANG=ON"],
}
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("config", choices=["Debug", "Release"])
parser.add_argument("--source", type=Path, default=Path.cwd())
parser.add_argument("--out", type=Path, default=Path("build/ci"))
parser.add_argument("--package", choices=["win32", "win64", "win64-mingw", "linux-x86_64"])
parser.add_argument("--sanitize", action="store_true")
parser.add_argument("--benchmarks", action="store_true", help="build and test the GAUL Benchmark Suite")
parser.add_argument("--backend", choices=backends, default="default")
parser.add_argument("--mpi-prefix", type=Path, help="use mpicc and mpiexec from PREFIX/bin with --backend mpi")
args = parser.parse_args()
runtime = None
if args.package:
    if args.package.startswith("win") != (os.name == "nt"):
        parser.error("Package target does not match the host OS")
    if args.package == "win64-mingw":
        runtime = dict(os.environ, PATH=str(Path(os.environ["SystemRoot"]) / "System32"))
if args.mpi_prefix and args.backend != "mpi":
    parser.error("--mpi-prefix requires --backend mpi")
if args.backend == "openmp":
    # Only parallel_check uses a thread-safe, deterministic scoring callback.
    os.environ["OMP_NUM_THREADS"] = "1"
src, out = args.source.resolve(), args.out.resolve()
build, reports = out / "build", out / "reports"
out.mkdir(parents=True, exist_ok=False)
reports.mkdir()
options = ["-G", "Ninja", f"-DCMAKE_BUILD_TYPE={args.config}"]
if args.backend in mpi_backends:
    # Pin the same compiler and launcher for GAUL and its installed clients.
    compiler, launcher = mpi_tools(args.backend, args.mpi_prefix)
    options += [f"-DMPI_C_COMPILER={compiler}", f"-DMPIEXEC_EXECUTABLE={launcher}"]
    run(launcher, "--version")
if args.sanitize:
    flags = "-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer"
    options += [f"-DCMAKE_{lang}_FLAGS={flags}" for lang in ("C", "CXX")]
run("cmake", "-S", src, "-B", build, *options, *backends[args.backend],
    f"-DGAUL_BUILD_BENCHMARKS={'ON' if args.benchmarks else 'OFF'}",
    f"-DPython3_EXECUTABLE={sys.executable}")
run("cmake", "--build", build, "--parallel", "4")
exclude = ["-E", "^benchmark_"] if args.benchmarks else []
run("ctest", "--test-dir", build, "-j2", "--output-on-failure", "--no-tests=error",
    *exclude, "--output-junit", reports / "ctest.xml")
check_tests()
if args.benchmarks:
    report = reports / "benchmarks.xml"
    run("ctest", "--test-dir", build, "-R", "^benchmark_", "-j2", "--no-tests=error",
        "--output-on-failure", "--output-junit", report)
    require_tests(report, {
        "benchmark_adaptive", "benchmark_basis", "benchmark_basis_replay",
        "benchmark_binary", "benchmark_cost", "benchmark_real", "benchmark_robustness", "benchmark_local",
        "benchmark_rotation", "benchmark_runner", "benchmark_scaling",
        "benchmark_statistics", "benchmark_survival", "benchmark_timing", "benchmark_zdt",
    })
if args.sanitize:
    # Exercise allocation failure and concurrent calls in the isolated
    # instrumented build, without adding test hooks to the installed ABI.
    study = out / "sort"
    run("cmake", "-S", src / "tests/sort", "-B", study, *options)
    run("cmake", "--build", study, "--target", "sort_study", "--parallel", "4")
    run("ctest", "--test-dir", study, "-R", "^sort_contract$", "--no-tests=error",
        "--output-on-failure", "--output-junit", reports / "sort.xml")
    swarm = out / "pso"
    run("cmake", "-S", src / "tests/pso", "-B", swarm, *options, "-DGAUL_BUILD_EXAMPLES=OFF")
    run("cmake", "--build", swarm, "--target", "pso_failures", "pso_study", "--parallel", "4")
    pso_tests = {"pso_failures", "pso_api_boundaries", "pso_api_diversity", "pso_coupled"}
    run("ctest", "--test-dir", swarm, "-R", "^(" + "|".join(sorted(pso_tests)) + ")$",
        "--no-tests=error", "--output-on-failure", "--output-junit", reports / "pso.xml")
    require_tests(reports / "pso.xml", pso_tests)
if args.sanitize or args.backend == "openmp" or args.backend in mpi_backends:
    survival = out / "survival"
    run("cmake", "-S", src / "tests/survival", "-B", survival, *options,
        *backends[args.backend], "-DGAUL_BUILD_EXAMPLES=OFF")
    run("cmake", "--build", survival, "--target", "survival_study", "--parallel", "4")
    run("ctest", "--test-dir", survival, "-R", "^survival_", "--no-tests=error",
        "--output-on-failure", "--output-junit", reports / "survival.xml")
prefix = out / "prefix"
run("cmake", "--install", build, "--prefix", prefix)
consumer(package(prefix) if args.package else prefix)
print("Verified", out)
