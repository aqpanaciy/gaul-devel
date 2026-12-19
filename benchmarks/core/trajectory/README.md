# K5 · Sequential trajectory comparison

Build in separate directories with CMake 3.20+, Ninja and Python 3.9+.
This standalone project builds GAUL, its normal quality worker and
the diagnostic worker. No trace code is compiled into GAUL. Do not use
these callbacks concurrently. They hold process-local mutable state.

From the repository root on Linux:

```sh
for m in Release Debug; do
  CC=gcc cmake -S benchmarks/core/trajectory -B build/k5/$m -G Ninja -DCMAKE_BUILD_TYPE=$m
  cmake --build build/k5/$m --parallel 4
done
python3 -B benchmarks/core/trajectory/run.py build/k5/Release build/k5/Debug results/gcc events/gcc --revision "$(git rev-parse HEAD)" --k4 gcc
```

In an MSVC x64 developer prompt:

```bat
for %m in (Release Debug) do cmake -S benchmarks/core/trajectory -B build/k5/%m -G Ninja -DCMAKE_BUILD_TYPE=%m
for %m in (Release Debug) do cmake --build build/k5/%m
for /f %r in ('git rev-parse HEAD') do python -B benchmarks/core/trajectory/run.py build/k5/Release build/k5/Debug results/msvc events/msvc --revision %r --k4 msvc
```

Use new results and event directories. To compare two source revisions
build each independently with the same harness and pass the candidate
commit as `--candidate-revision`. Both build directories must contain
the workers and the GAUL library for the same OS. Omit `--k4` when the
older compiler-specific controls are not applicable. A single worker
run takes a case name, seed, action and size. For example:

```sh
build/k5/Release/trajectory onemax 12345678 run 100
python3 -B benchmarks/core/trajectory/verify.py verify results/gcc --archive events/gcc
python3 -B benchmarks/core/trajectory/test_trajectory.py events/gcc
python3 -B benchmarks/core/trajectory/verify.py compare events/gcc events/msvc comparison.csv
python3 -B benchmarks/core/trajectory/verify.py diff events/gcc/zdt3-100-12450407.csv.gz events/msvc/zdt3-100-12450407.csv.gz
```

The last command returns 1 for any difference and prints its first
location as JSON. The matrix comparison records all exact outcomes,
fails on binary or structural differences and reports floating-point
differences separately. The within-toolchain run requires exact equality
of every field, including real-valued fields. The verifier without
`--archive` checks compact files and coverage only.

## gaul-core-k5-v1

- `manifest.json` records the compiler, source revision, hashes of
  both libraries and workers, seeds and event column order.
- `runs.csv` records event, evaluation, release and reused-ID counts,
  quality and resume checks, K4 boundary count and the SHA-256 of
  each uncompressed headerless ASCII event stream with LF endings.
- `trace.csv` records ordered member and generator digests per boundary.
  `negative.csv` gives the first actual tie-swap difference for each
  seed. `SHA256SUMS` covers the four compact files.
- Each gzip file includes generation, event type, ID, rank, mother
  and father IDs, size, free-index cursor, evaluation count, genome,
  fitness, objective vector and generator snapshot. Missing references
  use −1. At destruction rank lookup may already exclude the last item.
  The chromosome callback never reads a freed objective vector. Bit
  genomes use allele order. Each double is 16 hexadecimal digits.
  Generator bytes appear at boundaries. Rows are one-based in diagnostics,
  ranks, IDs, coordinates and generator byte offsets are zero-based.

Use the runner for split experiments. It creates a private temporary
directory for each pair. The worker's `save` action writes fixed names
`population.dat` and `state.bin` in the current directory. Use only a
fresh directory and matching locally generated files for `resume`.
These files are private same-host test fixtures. See the
[report](../../../docs/benchmark-core-k5-0.1853.md) for scope and limits.
