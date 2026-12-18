"""Run GAUL regression tests against an existing build (Python 3.9+)."""
import argparse
import difflib
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import tempfile

HERE = Path(__file__).resolve().parent
GOLDEN = ("test_ga", "test_sd", "test_sd2",
          "test_simplex", "test_simplex2", "test_utils", "test_bitstrings")
NONFINITE = re.compile(rb"\b(?:nan|inf(?:inity)?|1\.#(?:ind|qnan|snan))\b", re.I)


def check_prng(output):
    trials = re.findall(rb"^chisq = \S+ - (PASSED|FAILED)$", output, re.M)
    if len(trials) != 200 or not output.endswith(b"Routines produce sufficiently random numbers.\n"):
        return "incomplete PRNG output"
    failures = trials.count(b"FAILED")
    if failures > 30:
        return f"{failures}/200 chi-square failures (limit 30)"


def run(args, work, name, *params, label=None, reference=None, population=None):
    label = label or name
    exe = args.bin_dir / (name + (".exe" if os.name == "nt" else ""))
    command = [str(exe), *params]
    errors = []
    code = None
    stdout = work / (label + ".stdout")
    with stdout.open("wb") as out, (work / (label + ".stderr")).open("wb") as err:
        try:
            code = subprocess.run(command, cwd=work, stdin=subprocess.DEVNULL,
                                  stdout=out, stderr=err, timeout=args.timeout).returncode
        except subprocess.TimeoutExpired:
            errors.append("timeout")
        except OSError as exc:
            errors.append(str(exc))
    result = dict(name=label, command=command, exit_code=code, status="PASS", reasons=errors)
    if code is None:
        result["status"] = "FAIL"
        return result
    output = stdout.read_bytes().replace(b"\r\n", b"\n")
    if code:
        errors.append(f"exit {code}")
    for line in output.splitlines():
        if line.startswith(b"FATAL ERROR:"):
            errors.append(line.decode("utf-8", errors="replace"))
            break
    if name == "test_slang" and not code and output.strip() == b"Support for S-Lang was not compiled.":
        result.update(status="SKIP", reasons=["S-Lang disabled"])
        return result
    if NONFINITE.search(output):
        errors.append("non-finite value")
    if name == "test_prng":
        reason = check_prng(output)
        if reason:
            errors.append(reason)
    elif b"FAILED" in output:
        errors.append("FAILED in output")
    if population:
        path = work / population
        if not path.is_file() or not path.stat().st_size or b"With score =" not in output:
            errors.append("missing population or score")
    if reference:
        expected = args.references / reference
        if not expected.is_file():
            errors.append("missing " + reference)
        else:
            baseline = expected.read_bytes().replace(b"\r\n", b"\n")
            if baseline != output:
                errors.append("output differs")
                delta = difflib.diff_bytes(difflib.unified_diff, baseline.splitlines(True),
                                           output.splitlines(True), expected.name.encode(),
                                           stdout.name.encode())
                (work / (label + ".diff")).write_bytes(b"".join(delta))
    if errors:
        result["status"] = "FAIL"
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--require-slang", action="store_true")
    parser.add_argument("--bin-dir", type=Path, default=HERE)
    parser.add_argument("--references", type=Path, default=HERE / "testout")
    parser.add_argument("--reports", type=Path, default=HERE / "reports")
    parser.add_argument("--timeout", type=float, default=60)
    args = parser.parse_args()
    if args.timeout <= 0:
        parser.error("timeout must be positive")
    args.bin_dir = args.bin_dir.resolve()
    args.reports.mkdir(parents=True, exist_ok=True)
    work = Path(tempfile.mkdtemp(dir=args.reports.resolve(), prefix="run-"))
    print("Report:", work, flush=True)
    if os.name == "nt":
        import ctypes
        ctypes.windll.kernel32.SetErrorMode(3)  # No critical-error or crash dialogs.
    results = [run(args, work, name, reference=name + ".out") for name in GOLDEN]
    results.append(run(args, work, "test_de", reference="test_de_binomial.out"))
    results.append(run(args, work, "test_moga", reference="test_moga_best.out"))
    results.append(run(args, work, "test_moga", "--legacy-best",
                       label="test_moga_legacy", reference="test_moga.out"))
    results.append(run(args, work, "test_prng"))
    results.append(run(args, work, "test_serialization"))
    saved = run(args, work, "test_io", "-n", "2", "-o", "pop1.dat",
                label="test_io_save", population="pop1.dat")
    results.append(saved)
    if saved["status"] == "PASS":
        results.append(run(args, work, "test_io", "-n", "1", "-i", "pop1.dat",
                           "-o", "pop2.dat", label="test_io_reload", population="pop2.dat"))
    else:
        results.append(dict(name="test_io_reload", status="SKIP", reasons=["save failed"]))
    shutil.copyfile(HERE / "test_slang.sl", work / "test_slang.sl")
    results.append(run(args, work, "test_slang", "--script", "test_slang.sl",
                       reference="test_slang_fisher_yates.log"))
    if results[-1]["status"] == "SKIP":
        if args.require_slang:
            results[-1]["status"] = "FAIL"
    else:
        # Keep separate test.pop files. Each script must load its own population.
        legacy = work / "legacy"
        legacy.mkdir()
        shutil.copyfile(HERE / "test_slang.sl", legacy / "test_slang.sl")
        results.append(run(args, legacy, "test_slang", "--legacy-sus", "--script",
                           "test_slang.sl", label="test_slang_legacy", reference="test_slang.log"))
        if results[-1]["status"] == "SKIP":
            results[-1]["status"] = "FAIL"
    (work / "results.json").write_text(json.dumps(results, indent=2), encoding="utf-8")
    for item in results:
        print(item["status"], item["name"], ", ".join(item["reasons"]))
    return int(any(item["status"] == "FAIL" for item in results))


if __name__ == "__main__":
    raise SystemExit(main())
