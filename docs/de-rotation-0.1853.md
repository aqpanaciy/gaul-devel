# JADE and SHADE under rotations and deadlines (6.4.4)

**Keep JADE as the first candidate for this mix of functions.** Under
the 100 ms deadline it solved seven additional rotated cases. Both
methods solved exactly the same 120 cases at 50 ms. Retain SHADE as a
comparison for rotated Rastrigin, where both methods missed every
strict target but SHADE often finished closer.

## Results

Strict successes (absolute error at most 1e-6) and median work by
method. Calls are medians across cases, with three repeats per case.

| Orientation | Budget | JADE hits | SHADE hits | JADE calls | SHADE calls |
| --- | --- | ---: | ---: | ---: | ---: |
| Identity | 50 ms | 56/80 | 48/80 | 44200 | 42000 |
| Identity | 100 ms | 71/80 | 66/80 | 93600 | 87150 |
| Identity | 100000 calls | 79/80 | 80/80 | 100000 | 100000 |
| Rotated | 50 ms | 120/240 | 120/240 | 43350 | 41200 |
| Rotated | 100 ms | 151/240 | 144/240 | 88200 | 84050 |
| Rotated | 100000 calls | 181/240 | 154/240 | 100000 | 100000 |

On rotated cases JADE completed 4.6% more evaluations at 50 ms and
4.8% more at 100 ms (median of paired ratios). At equal calls the
median elapsed times were 113.43 and 118.60 ms respectively. The
median paired throughput advantage was 4.4%. This measures the entire
solver and objective on one machine. It cannot isolate controller overhead.

For the rotated 100 ms checkpoint, JADE hits by pass were 152, 152
and 151. Two cases changed hit status between passes. SHADE reached
the same 144 targets in every pass. None of the 50 ms rotated hits
changed. At 100000 calls all 640 method-case combinations reproduced
their first strict hit and final error exactly in all three passes.

### Effects of rotation

Each entry gives JADE / SHADE strict successes. The first column uses
eight seeds. The remaining columns use 24 rotation-seed pairs per row.

| Task | Identity 100k | Rotated 50 ms | Rotated 100 ms | Rotated 100k |
| --- | ---: | ---: | ---: | ---: |
| Sphere 10D | 8 / 8 | 24 / 24 | 24 / 24 | 24 / 24 |
| Sphere 20D | 8 / 8 | 24 / 24 | 24 / 24 | 24 / 24 |
| Rosenbrock 10D | 8 / 8 | 24 / 24 | 24 / 24 | 24 / 24 |
| Rosenbrock 20D | 7 / 8 | 0 / 0 | 2 / 0 | 24 / 8 |
| Rastrigin 10D | 8 / 8 | 0 / 0 | 0 / 0 | 0 / 0 |
| Rastrigin 20D | 8 / 8 | 0 / 0 | 0 / 0 | 0 / 0 |
| Ackley 10D | 8 / 8 | 24 / 24 | 24 / 24 | 24 / 24 |
| Ackley 20D | 8 / 8 | 0 / 0 | 24 / 24 | 24 / 24 |
| Ellipsoid 10D | 8 / 8 | 24 / 24 | 24 / 24 | 24 / 24 |
| Ellipsoid 20D | 8 / 8 | 0 / 0 | 5 / 0 | 13 / 2 |

The 27 extra rotated hits at equal calls all came from Rosenbrock 20D
and Ellipsoid 20D. At 100 ms their median errors were 4.56e-4 versus
3.36 and 3.32e-4 versus 0.128 respectively. Those differences persist
at equal calls, so throughput alone cannot explain the advantage.

Rotation was most damaging for Rastrigin. At 100 ms the median errors
were 4.13 versus 3.10 in 10D and 34.11 versus 33.29 in 20D. At 100000
calls SHADE had lower error on 18/24 and 20/24 pairs respectively.
The 20D median fell to 18.11 for JADE and 14.14 for SHADE. Both
profiles need further study on coupled multimodal functions. With
only three rotations and eight shared seeds, these are descriptive
comparisons, not independent samples of 240 functions.

## Design

Use both complete [6.4.3 profiles](de-adaptive-0.1853.md), including
their respective p-best schedules, a population of 100, a frozen external
archive during mutation and the built-in generator. The public GAUL API
and defaults are unchanged.

For each of 10D and 20D, cross seeds 185390 through 185397 with the
identity and three independent rotations. Use the same matrices for
all functions, methods and optimizer seeds. Each method has 80 identity
cases and 240 rotated cases. Three passes measure timing variability
for 640 distinct method-case combinations, giving 1920 measured runs.
The repeats share random streams. Treat them as repeated measurements,
not additional seeds. Do not pool the identity with the rotated cases.

The first four functions keep their [original formulas and search
boxes](../benchmarks/continuous/tasks.c). Add an ellipsoid on the Sphere
box with weights 10^(6i/(D-1)), i from 0 to D-1. Evaluate at
y = c + Q(x-c), with c the all-ones vector for Rosenbrock and zero
elsewhere. Clip the candidate x to the original box. The transformed
coordinates y can leave that box. This keeps the optimum fixed and
prevents an extra repair from changing the objective. The feasible box
stays axis aligned. Even the identity uses a dense matrix multiply.
Sphere gives a rotation-invariant control up to floating-point rounding.

For each nonidentity matrix, seed Python Random with 644000 + 10D + index
(index 1 through 3). Apply Householder reflections on successively smaller
subspaces using normalized Gaussian directions. Both dimensions are even,
so the determinant is positive. Save the exact matrices as qD-index.txt.
The C worker checks orthogonality to 1e-12 and zero error at the optimum.
Regenerating the matrices on Windows changed entries by up to 3.54e-16
relative to Linux. Use --matrices with the reference directory to load
the exact inputs after verifying their checksums.
The driver checks initial coordinate hashes across orientations and methods,
and exact replay of the final error and first strict hit at 100000 calls.

## Timing protocol

Use a single sequential worker at a time pinned to logical CPU 4 on
an Intel Xeon X5675 (3.07 GHz), Ubuntu 26.04.1 under WSL2, Linux
6.18.58.1, GCC 15.2.0 Release (-O3 -DNDEBUG). Warm up both profiles on
rotated Rastrigin 20D with seed 185399. Shuffle the case order in each
pass with a dedicated stream seeded at 644. Run each pair consecutively.
Alternate the first method by seed, rotation and pass.

Read CLOCK_MONOTONIC before seeding and after each complete generation.
Include initialization, objective calls, dense transforms, clipping,
selection, ranking, archive and memory updates. Exclude process startup,
matrix preparation and validation, formatting and file I/O. Capture the
last fully committed generation at or before 50 and 100 ms. Continue
until both deadlines have passed and 100000 calls have been evaluated.
All three observations share one trajectory. No late generation counts
towards a deadline. Time to complete 100000 calls includes initialization.

Take medians of the three measurements within each case for each metric.
A strict hit means absolute error at most 1e-6 in at least two passes.
Mixed counts indicate a hit in only one or two passes. Compare paired
throughput as JADE calls divided by SHADE calls under a deadline, or
SHADE elapsed time divided by JADE elapsed time at equal calls.
Host scheduling and clock noise remain possible under WSL2.

The measured worker was built from 28e8174 plus the study changes.
SHA-256 of benchmark_adaptive was
`f9dbea3c113ddd247ee8350defba1384ae73542ce7d972ad1eff791977181f4e`.
All six GCC Release benchmark tests passed. The rotation test also
passed under ASan/UBSan, MSVC x86 and x64, and MinGW-w64 x64.
Windows checks cover correctness only. All reported timings use WSL2.

## Reproduction

Build benchmark_adaptive following the [guide](../benchmarks/README.md).
Use a fresh output directory and choose an available logical CPU.

```sh
b=build/bench/benchmarks
ref=docs/benchmark/0.1853/de-rotation
(cd "$ref" && sha256sum -c SHA256SUMS)
OMP_NUM_THREADS=1 taskset -c 4 python3 -B benchmarks/continuous/rotation.py \
    "$b/benchmark_adaptive" build/timed --matrices "$ref"
python3 -B benchmarks/continuous/rotation_report.py build/timed build/timed
python3 -B benchmarks/continuous/rotation_report.py "$ref" build/recomputed
cmp "$ref/SHA256SUMS" build/recomputed/SHA256SUMS
```

[Raw observations](benchmark/0.1853/de-rotation/timing.csv) include
generation-end elapsed seconds, calls, error and first strict hit in
calls (zero for a miss) for each checkpoint. Position zero ran first.
[Cells](benchmark/0.1853/de-rotation/cells.csv) report per-task medians.
[Summary](benchmark/0.1853/de-rotation/summary.csv) aggregates hits and
work across cases. [Paired outcomes](benchmark/0.1853/de-rotation/paired.csv)
separate unique hits and throughput. Recomputing the tables from saved
data is deterministic. A new measurement will change timings and may
change the number of generations completed before each deadline.
