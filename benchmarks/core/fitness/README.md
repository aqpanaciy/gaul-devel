# K4 · Fitness cost at fixed work

Use a fresh build directory per compiler and a new output directory.
This standalone harness needs Python 3.9+, CMake 3.20+ and Ninja. Run
from the repository root. In an x64 MSVC developer prompt:

```bat
cmake -S benchmarks/core/fitness -B build/k4 -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build/k4
for /f %r in ('git rev-parse HEAD') do python -B benchmarks/core/fitness/run.py build/k4 results/msvc --revision %r
```

On Linux with GCC:

```sh
CC=gcc cmake -S benchmarks/core/fitness -B build/k4 -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build/k4 --parallel 4
python3 -B benchmarks/core/fitness/run.py build/k4 results/gcc --revision "$(git rev-parse HEAD)"
python3 -B benchmarks/core/fitness/verify.py results/gcc results/msvc
python3 -B benchmarks/core/fitness/test_fitness.py results/gcc
```

Supply `--cpu` to identify the host explicitly. Use `--sizes 100` for
a smoke run, or `--case rescore --sizes 1000 --seed 12345678` for a
single pair. Use sizes divisible by 100 in [100, 10000]. The default
matrix runs all six cases at 100, 500, 1000 and 2000, plus OneMax at 5000.
Each pair runs the native objective and an additional 256 dependent
sines with the same seed. The extra result goes to a volatile sink.

All workers link the same unmodified GAUL library. Run an individual
worker as `build/k4/k4_trace 100 12345678 0 256` with size, seed, case
index (onemax, rescore, reject, climb, rosenbrock, zdt3) and delay.
The clean worker counts only the total number of evaluations. The
counts worker also classifies them. The phases worker adds individual
timers. The trace worker records generation boundaries and an extra
checkpoint after local search. No worker uses a time-based stop.

## gaul-core-k4-v1

- `manifest.json` identifies the source revision, compiler, host, worker
  hashes, fixed parameters and matrix. One process per configuration.
- `runs.csv` records wall milliseconds by worker, calls, clean throughput,
  time per generation (omitted for the combined climb workload), final
  fingerprint and the timed worker's clock interval and estimated split.
- `counters.csv` gives mutually exclusive counts and raw and adjusted
  milliseconds by phase. Rejected evaluations are excluded from the
  accepted offspring bin. A rejected score still costs one evaluation.
- `trace.csv` gives size, call count and 64-bit fingerprints for the
  ordered population, cumulative evaluated genomes and scores with phase
  labels, and built-in PRNG state. Doubles are compared by bit pattern.
- `summary.csv` gives the clean median, range, median of within-seed
  clean time ratios relative to zero delay, median fitness percentage,
  time doubling ratios when available and timer overhead as a ratio
  of medians. `report.md` is a compact view. `SHA256SUMS` covers all six files.

The verifier checks file hashes, the matrix, phase totals, matching
trajectories and recomputed summaries. For two bundles it also requires
exact binary trajectories across compilers and reports exact matches
for real-valued cases separately. See the [study](../../../docs/benchmark-core-k4-0.1853.md)
for workload definitions, calibration limits and results.

## Optional callback replay

The fifth executable is for diagnosis only. Capture each platform's
native real cases in a fresh directory, then compare the two captures
on one host. Use little-endian IEEE binary64 on both systems.

```sh
python3 -B benchmarks/core/fitness/detail.py capture build/k4/k4_detail results/gcc detail-gcc
python -B benchmarks/core/fitness/detail.py capture build/k4/k4_detail.exe results/msvc detail-msvc
python3 -B benchmarks/core/fitness/detail.py compare detail-gcc detail-msvc differences.csv
```

Each record contains the clipped coordinates followed by scalar fitness
and, for ZDT3, both objective components. The CSV counts differing
records, gives the first differing call (one-based) and the maximum
absolute component difference. It is separate from the timing bundles.
The negative test above modifies temporary copies and refreshes
checksums to test the accounting and trace checks independently.
