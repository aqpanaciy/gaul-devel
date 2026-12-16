"""Capture the installed GAUL C interface and deterministic release probes."""
import argparse
import hashlib
import os
from pathlib import Path
import re
import shutil
import subprocess


def run(*args):
    p = subprocess.run(args, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                       text=True, errors="replace", timeout=180)
    if p.returncode:
        print(p.stdout[-3000:])
        p.check_returncode()
    return p.stdout


def write(path, data):
    path.write_bytes(data.encode("utf-8"))


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def interface(prefix, project, out, msvc):
    include = prefix / "include"
    headers = sorted(p.relative_to(include).as_posix() for p in include.rglob("*.h"))
    write(out / "headers.txt", "".join(h + "\n" for h in headers))
    unit = project / "layout.c"
    includes = "#include <stddef.h>\n#include <stdio.h>\n#include <gaul.h>\n"
    includes += "".join("#include <" + h + ">\n" for h in headers
                        if "gaul_config" not in h and h != "gaul.h")
    write(unit, includes)
    cmd = ["cl", "/nologo", "/E", "/MD"] if msvc else ["gcc", "-E"]
    if os.name == "nt":
        cmd.extend(["-DWIN32", "-DGAUL_CMAKE_CONFIG"])
    lines = run(*cmd, "-I" + str(include), unit).splitlines()
    active = False
    body = []
    for line in lines:
        marker = re.match(r'^#(?:line)?\s+\d+\s+"([^"]+)"', line)
        if marker:
            active = Path(marker[1]).resolve().is_relative_to(include)
        elif active and not line.startswith("#"):
            body.append(line)
    decl = " ".join(" ".join(body).split())
    write(out / "declarations.txt", decl.replace("; ", ";\n") + "\n")
    # The release headers use flat records with simple fields and fixed arrays.
    code = [includes, "int main(void) {"]
    types = ["void *", "long", "size_t", "boolean"]
    for kind, tag, fields, alias in re.findall(
            r"\b(struct|enum)\s*(\w*)\s*\{([^{}]*)\}\s*(\w*)\s*;", decl):
        name = alias or (kind + " " + tag if tag else "")
        if name:
            types.append(name)
        if kind == "enum":
            for entry in fields.split(","):
                if entry.strip():
                    key = entry.partition("=")[0].strip()
                    code.append(f'printf("{key} %d\\n", (int){key});')
        else:
            for field in fields.split(";"):
                for item in field.split(","):
                    if item.strip():
                        key = re.findall(r"\w+", item.partition("[")[0])[-1]
                        code.append(f'printf("{name}.{key} %zu\\n", offsetof({name}, {key}));')
    if "struct population_t" not in types or "struct entity_t" not in types:
        raise ValueError("Missing public structures")
    for name in types:
        code.append(f'printf("{name} %zu\\n", sizeof({name}));')
    write(unit, "\n".join(code + ["return 0;", "}"]) + "\n")


def exports(prefix, out):
    if os.name == "nt":
        table = run("objdump", "-p", prefix / "bin/gaul.dll").partition(
            "[Ordinal/Name Pointer] Table")[2]
        names = re.findall(r"\+base\[\s*\d+\]\s+\w+\s+(\S+)", table)
        if not names:
            raise ValueError("Missing PE exports")
        write(out / "gaul.dll.txt", "\n".join(sorted(names)) + "\n")
    else:
        for lib in sorted((prefix / "lib").glob("*.so")):
            table = run("nm", "-D", "--defined-only", "--format=posix", lib)
            names = [" ".join(line.split()[:2]) for line in table.splitlines()]
            write(out / (lib.name + ".txt"), "\n".join(sorted(names)) + "\n")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for key in ("source", "prefix", "out"):
        parser.add_argument("--" + key, type=Path, required=True)
    parser.add_argument("--population", type=Path)
    parser.add_argument("--autotools", action="store_true")
    parser.add_argument("--msvc", action="store_true")
    args = parser.parse_args()
    src, prefix, out = args.source.resolve(), args.prefix.resolve(), args.out.resolve()
    out.mkdir(parents=True)
    project, build = out / "project", out / "build"
    shutil.copytree(src / "tests/consumer", project)
    interface(prefix, project, out, args.msvc)
    exports(prefix, out)
    cmake = (project / "CMakeLists.txt").read_text()
    if args.autotools:
        libs = ";".join(str(prefix / "lib" / f"lib{name}.so")
                        for name in ("gaul", "gaul_util", "nn_util"))
        cmake = cmake.replace("find_package(GAUL CONFIG REQUIRED)", f"""
add_library(GAUL::gaul INTERFACE IMPORTED)
set_target_properties(GAUL::gaul PROPERTIES
  INTERFACE_INCLUDE_DIRECTORIES "{prefix}/include"
  INTERFACE_LINK_LIBRARIES "{libs};m;pthread")
""")
    if os.name != "nt":
        os.environ["LD_LIBRARY_PATH"] = str(prefix / "lib")
    for name in ("saveload", "onemax", "onemax_mt19937"):
        shutil.copy(src / "examples" / (name + ".c"), project)
    shutil.copy(Path(__file__).with_name("sort.c"), project)
    shutil.copy(Path(__file__).with_name("records.c"), project)
    mt = (project / "onemax_mt19937.c").read_text()
    hook = mt[mt.index("static boolean report("):mt.index("int main(")]
    original = (project / "onemax.c").read_text()
    traced = original.replace("int main(", hook.replace("BITS", "NBITS") + "int main(")
    write(project / "trace.c", re.sub(r"NULL,(?=\s*/\* GAgeneration_hook)", "report,", traced))
    for name in ("saveload", "layout", "sort", "records", "onemax", "trace", "onemax_mt19937"):
        cmake += f"\nadd_executable({name} {name}.c)\ntarget_link_libraries({name} PRIVATE GAUL::gaul)\n"
    write(project / "CMakeLists.txt", cmake)
    flags = ["-DCMAKE_C_COMPILER=cl", "-DCMAKE_CXX_COMPILER=cl"] if args.msvc else []
    log = run("cmake", "-S", project, "-B", build, "-G", "Ninja", *flags,
              "-DCMAKE_BUILD_TYPE=Release", "-DCMAKE_EXPORT_COMPILE_COMMANDS=ON",
              f"-DCMAKE_PREFIX_PATH={prefix}")
    write(out / "configure.log", log)
    run("cmake", "--build", build, "-j", "5")
    write(out / "consumer.log", run("ctest", "--test-dir", build, "--no-tests=error",
                                   "--output-on-failure", "--output-junit", out / "consumer.xml"))

    def execute(name, *options):
        return run(build / (name + (".exe" if os.name == "nt" else "")), *options)

    for name in ("layout", "sort", "trace", "onemax_mt19937"):
        data = execute(name)
        if data != execute(name):
            raise ValueError("Unstable " + name)
        write(out / (name + ".txt"), data)
    if execute("onemax").splitlines()[-2:] != (out / "trace.txt").read_text().splitlines()[-2:]:
        raise ValueError("Hook changed the final result")
    for name in ("trace", "onemax_mt19937"):
        rows = re.findall(r"^(\d+) \d+ [01]{64}$", (out / (name + ".txt")).read_text(), re.M)
        if list(map(int, rows)) != list(range(101)):
            raise ValueError("Incomplete trajectory " + name)
    if args.population:
        shutil.copy(args.population, out / "original.dat")
    else:
        execute("saveload", "-n", "2", "-o", out / "original.dat")
    for source, target in [("original", "resumed"), ("original", "repeat"), ("resumed", "verified")]:
        shutil.copy(out / (source + ".dat"), out / "working.dat")
        write(out / (target + ".log"), execute("saveload", "-n", "1", "-i", out / "working.dat",
                                               "-o", out / (target + ".dat")))
    if digest(out / "repeat.dat") != digest(out / "resumed.dat"):
        raise ValueError("Inconsistent population replay")
    files = sorted([*out.glob("*.txt"), *out.glob("*.dat")])
    write(out / "SHA256SUMS", "".join(f"{digest(p)}  {p.name}\n" for p in files))
    print("Captured", out)


if __name__ == "__main__":
    main()
