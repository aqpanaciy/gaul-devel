# K6 · Core regression detector

This standalone project builds private workers. It leaves the installed
library, quality runner, v1 bundle readers and CI unchanged. Use Python
3.9+, CMake 3.20+ and Ninja. Run from the repository root. The checked-in
reference covers GCC 15.2 on Linux and MSVC 19.52 x64 on Windows with
the exact Release flags recorded in K3. Other toolchains need their own
reviewed profiles.

## Reproduce the proof

Create two independent builds. The example uses the same GAUL revision
for both and enables faults only in individual candidate processes.
Use fresh paths. Complete all builds before starting paired measurements.

```sh
for side in control candidate; do
  for m in OFF ON; do
    CC=gcc cmake -S benchmarks/core/regression -B build/k6/$side/$m -G Ninja -DCMAKE_BUILD_TYPE=Release -DCOUNTS=$m
    cmake --build build/k6/$side/$m --parallel 4
  done
done
python3 -B benchmarks/core/regression/detect.py build/k6/control build/k6/candidate results/k6/gcc --host gcc --revision "$(git rev-parse HEAD)" --prove
python3 -B benchmarks/core/regression/test_regression.py results/k6/gcc
```

In an x64 MSVC developer prompt:

```bat
for %s in (control candidate) do for %m in (OFF ON) do cmake -S benchmarks/core/regression -B build/k6/%s/%m -G Ninja -DCMAKE_BUILD_TYPE=Release -DCOUNTS=%m
for %s in (control candidate) do for %m in (OFF ON) do cmake --build build/k6/%s/%m
for /f %r in ('git rev-parse HEAD') do python -B benchmarks/core/regression/detect.py build/k6/control build/k6/candidate results/k6/msvc --host msvc --revision %r --prove
python -B benchmarks/core/regression/test_regression.py results/k6/msvc
```

Supply `--cpu` to record the model explicitly. For a real comparison,
build control and candidate from their respective checkouts with the
same harness. Keep the build directories on the same host and use their
original locations. Run the detector from the trusted control checkout.
Omit `--prove`, pass the control commit to `--revision` and specify
`--candidate-revision` with the candidate commit. These labels are
user-supplied. Actual worker and library hashes are also recorded.
The reference library must satisfy the pinned controls. To reproduce
the initial release study on the earlier library, use the K6 harness
with library sources at the commit in the study report.

```sh
python3 -B benchmarks/core/regression/detect.py CONTROL CANDIDATE NEW_OUTPUT --host gcc --revision CONTROL_SHA --candidate-revision CANDIDATE_SHA
```

Replace the uppercase placeholders. For shared hosts use `--no-time`
to skip timing. In proof mode this skips the fifth fault. Never
interpret a skipped timing test as evidence of unchanged speed.

## Reading the result

For the [0.1853 acceptance replay](../../../docs/benchmark-acceptance-0.1853.md),
use the K1 build root, the verified K5 results directory and the K6
control build on the corresponding host. For example, on Linux run

```sh
python3 -B benchmarks/core/regression/replay.py build/k6/control --host gcc --k1 build/k1 --k5 results/gcc
```

This checks K1 counters and traces, K3 allocation cases, states and
counters, K4 evaluation counts and final populations and the K5 CSV
files against that compiler's controls. Run it outside timed comparisons.
The K2 drivers have separate CTest checks.

### Detector exit codes and files

- Exit 0 means the selected checks passed. In proof mode the four
  deterministic regressions must be identified correctly on each seed
  and the slow worker must be detected if timing is enabled. Clean
  and replay runs must pass. In candidate mode any reported regression
  is unexpected.
- Exit 1 indicates a regression or failed demonstration. Exit 2
  indicates an inconclusive timing comparison. Exit 3 indicates
  incompatible inputs, an invalid reference or a worker error. Inspect
  `result.json` before using the data. A failed measurement is not a pass.
- The `gaul-core-k6-v1` bundle includes `manifest.json` with reference
  and build identity and a reproduction command, `result.json` with
  verdicts, first differences and timing votes, `counters.csv` with
  K3 phase metrics, `trace.csv` with canonical K5 stream hashes,
  `timings.csv` with the original pairs including warm-up round zero
  when enabled, `summary.csv`, `report.md` and `SHA256SUMS`.
  [K3](../memory/README.md) defines counter units.
- `test_regression.py` without arguments tests the decision rules and
  compatibility checks. With directories it also audits complete timed
  proof bundles. Run it on the committed evidence with
  `python -B benchmarks/core/regression/test_regression.py docs/benchmark/0.1853/core/k6/gcc docs/benchmark/0.1853/core/k6/msvc`.

See the [study report](../../../docs/benchmark-core-k6-0.1853.md)
for compatibility checks, decision rules and the baseline review process.
