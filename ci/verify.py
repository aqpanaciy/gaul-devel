"""Build, test, install and exercise GAUL from a fresh directory."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import xml.etree.ElementTree as ET


def run(*args, cwd=None):
    command = list(map(str, args))
    print("+", *command, flush=True)
    with (reports / "commands.log").open("ab") as log:
        log.write((" ".join(command) + "\n").encode())
        log.flush()
        result = subprocess.run(command, cwd=cwd, stdout=log, stderr=subprocess.STDOUT)
    if result.returncode:
        print((reports / "commands.log").read_bytes()[-5000:].decode(errors="replace"))
        result.check_returncode()


def check_tests():
    cases = ET.parse(reports / "ctest.xml").findall(".//testcase")
    skipped = {case.get("name") for case in cases if case.find("skipped") is not None}
    expected = {"struggle_mp", "struggle_mpi", "struggle5_mp", "struggle5_mpi",
                "struggle5_forked"}
    if os.name == "nt":
        expected.update({"struggle_threaded", "struggle5_threaded",
                         "struggle_forked", "wildfire_forked"})
    print(len(cases), "checks, skipped:", sorted(skipped), flush=True)
    if len(cases) != 51 or skipped != expected:
        raise SystemExit("Unexpected CTest coverage or skips")
    (results,) = (build / "reports").rglob("results.json")
    rows = json.loads(results.read_text())
    if (sum(row["status"] == "PASS" for row in rows) != 13 or
            [row["name"] for row in rows if row["status"] == "SKIP"] != ["test_slang"]):
        raise SystemExit("Unexpected regression coverage")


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
    restored = out / "restored"
    shutil.unpack_archive(archive, restored)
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
    run("ctest", "--test-dir", client, "--output-on-failure", "--no-tests=error",
        "--output-junit", reports / "consumer.xml")
    exe = client / ("saveload.exe" if os.name == "nt" else "saveload")
    original = reports / "original.dat"
    run(exe, "-n", "2", "-o", original, cwd=reports)
    saved = original.read_bytes()
    if not saved:
        raise SystemExit("Empty population")
    working = reports / "working.dat"
    shutil.copy(original, working)
    resumed = reports / "resumed.dat"
    run(exe, "-n", "1", "-i", working, "-o", resumed, cwd=reports)
    if (original.read_bytes() != saved or working.read_bytes() != saved or
            not resumed.stat().st_size or resumed.read_bytes() == saved):
        raise SystemExit("Population did not advance or input was modified")
    run(exe, "-n", "1", "-i", resumed, "-o", reports / "verified.dat", cwd=reports)


parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("config", choices=["Debug", "Release"])
parser.add_argument("--source", type=Path, default=Path.cwd())
parser.add_argument("--out", type=Path, default=Path("build/ci"))
parser.add_argument("--package", choices=["win32", "win64", "linux-x86_64"])
parser.add_argument("--sanitize", action="store_true")
args = parser.parse_args()
src, out = args.source.resolve(), args.out.resolve()
build, reports = out / "build", out / "reports"
out.mkdir(parents=True, exist_ok=False)
reports.mkdir()
options = ["-G", "Ninja", f"-DCMAKE_BUILD_TYPE={args.config}"]
if args.sanitize:
    flags = "-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer"
    options += [f"-DCMAKE_{lang}_FLAGS={flags}" for lang in ("C", "CXX")]
run("cmake", "-S", src, "-B", build, *options, f"-DPython3_EXECUTABLE={sys.executable}")
run("cmake", "--build", build, "--parallel", "4")
run("ctest", "--test-dir", build, "-j2", "--output-on-failure", "--no-tests=error",
    "--output-junit", reports / "ctest.xml")
check_tests()
prefix = out / "prefix"
run("cmake", "--install", build, "--prefix", prefix)
consumer(package(prefix) if args.package else prefix)
print("Verified", out)
