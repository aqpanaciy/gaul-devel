"""Install the pinned x64 w64devkit into this Windows Actions job only."""
import hashlib
import os
from pathlib import Path
import subprocess
import tempfile


VERSION = "2.11.0"
SHA256 = "54c2bb9962e8a30c8270e34c5efc3d5fee579f53087fa7d435b95fbba2af7b2b"
URL = (f"https://github.com/skeeto/w64devkit/releases/download/v{VERSION}/"
       f"w64devkit-x64-{VERSION}.7z.exe")


def main():
    root = Path(tempfile.mkdtemp(dir=os.environ["RUNNER_TEMP"], prefix="gaul-"))
    archive = root / "w64devkit.7z.exe"
    subprocess.run(["curl.exe", "--fail", "--location", "--retry", "3",
                    "--output", archive, URL], check=True)
    if hashlib.sha256(archive.read_bytes()).hexdigest() != SHA256:
        raise SystemExit("Incorrect w64devkit SHA-256")
    subprocess.run([archive, "-y", f"-o{root}"], cwd=root, check=True)
    tools = root / "w64devkit/bin"
    with open(os.environ["GITHUB_ENV"], "a", encoding="utf-8") as env:
        for key, name in (("CC", "gcc.exe"), ("CXX", "g++.exe")):
            compiler = tools / name
            target = subprocess.check_output([compiler, "-dumpmachine"], text=True).strip()
            version = subprocess.check_output([compiler, "-dumpfullversion"], text=True).strip()
            print(compiler, target, version)
            if target != "x86_64-w64-mingw32":
                raise SystemExit(f"Unexpected MinGW target: {target}")
            print(f"{key}={compiler.as_posix()}", file=env)
    with open(os.environ["GITHUB_PATH"], "a", encoding="utf-8") as path:
        print(tools, file=path)


if __name__ == "__main__":
    main()
