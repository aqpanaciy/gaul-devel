"""Collect CSVs on one host. Run the initial and repeat passes separately."""
import argparse
import json
from pathlib import Path
import platform
import subprocess
import sys
from analyze import BUILDS, matrix


def host():
    if sys.platform == "win32":
        import winreg
        with winreg.OpenKey(winreg.HKEY_LOCAL_MACHINE,
                            r"HARDWARE\DESCRIPTION\System\CentralProcessor\0") as key:
            cpu = winreg.QueryValueEx(key, "ProcessorNameString")[0]
    else:
        cpu = next((s.split(":", 1)[1] for s in Path("/proc/cpuinfo").read_text().splitlines()
                    if s.startswith("model name")), platform.processor())
    return dict(cpu=" ".join(cpu.split()), os=platform.platform(), threads=1)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("build", choices=BUILDS)
    parser.add_argument("sort", type=Path, help="ordinary K2 build")
    parser.add_argument("policy", type=Path, help="build with K2_SURVIVAL enabled")
    parser.add_argument("root", type=Path)
    parser.add_argument("--repeat", action="store_true")
    args = parser.parse_args()
    series = "repeat" if args.repeat else "initial"
    out = (args.root/"repeat" if args.repeat else args.root)/args.build
    compiler = (args.sort/"compiler.txt").read_text()
    if compiler != (args.policy/"compiler.txt").read_text() or "Release" not in compiler:
        parser.error("use matching Release builds")
    if args.repeat and compiler != (args.root/args.build/"compiler.txt").read_text():
        parser.error("different initial compiler")
    out.mkdir(parents=True, exist_ok=False)

    def capture(folder, name, arg, file):
        exe = folder/(name+".exe" if sys.platform == "win32" else name)
        with (out/file).open("xb") as stream:
            subprocess.run([str(exe.resolve()), arg], stdout=stream, check=True)

    if not args.repeat:
        (out/"host.json").write_text(json.dumps(host()), encoding="utf8")
        (out/"compiler.txt").write_text(compiler)
        capture(args.sort, "sorting", "check", "boundaries.txt")
        capture(args.sort, "sorting", "deep", "tails.txt")
        capture(args.policy, "survival", "check", "checks.txt")
    for group in sorted({key[0] for key, _ in matrix(args.build, series)}):
        if group == "survival":
            capture(args.policy, "survival", "time", group+".csv")
        elif group.startswith("cycle") or group == "large":
            capture(args.sort, "cycle", "10000" if group == "large" else group[5:], group+".csv")
        else:
            capture(args.sort, "sorting", group, group+".csv")


if __name__ == "__main__":
    main()
