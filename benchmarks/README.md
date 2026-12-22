# Running a GAUL trial

For sequential evolution at fixed population size and generation count,
see the separate [core scaling study](core/README.md). The
[sorting and survival study](core/sort/README.md) includes paired
measurements, the policy checks and an offline dashboard. The
[entity lifecycle study](core/memory/README.md) measures lookup costs,
allocation, deletion, reuse and logging. The
[fitness cost study](core/fitness/README.md) pairs native and expensive
evaluations and checks their full generation traces. The
[trajectory study](core/trajectory/README.md) locates the first
event mismatch and verifies split runs in fresh processes. The
[regression detector](core/regression/README.md) compares a candidate
with pinned core controls and can demonstrate five injected faults.

Enable the optional target with CMake 3.20 or newer. Use Python 3.9+
with its standard library. The C worker owns one sequential population
and all objective calls. The Python CLI checks the
[pilot matrix](../docs/benchmark/0.1853/matrix.json), reserves the directory,
runs one worker and writes [suite](../docs/benchmark-suite.md) artifacts.

```sh
cmake -S . -B build/bench -DGAUL_BUILD_BENCHMARKS=ON -DCMAKE_BUILD_TYPE=Release
cmake --build build/bench --target gaul_benchmark benchmark_audit benchmark_binary benchmark_real benchmark_cost benchmark_adaptive benchmark_basis benchmark_robustness benchmark_survival benchmark_front_cost benchmark_local
ctest --test-dir build/bench -R benchmark_ --output-on-failure
python3 -B benchmarks/run.py --worker build/bench/benchmarks/gaul_benchmark \
  --task onemax --algorithm ga --dimension 64 --budget 100000 \
  --seed 185310 --prng mt19937 --out build/trials/mt-185310
```

On Windows use `python` and `build/bench/gaul_benchmark.exe` next to the DLL.
For multi-configuration generators add `--config Release` to the build,
`-C Release` to CTest and the configuration directory before the executable.
With BUILD_TESTING disabled build only gaul_benchmark and skip CTest.
Keep the generated .build metadata beside the worker. Configure a fresh
build per revision. For exported sources pass
`-DGAUL_BENCHMARK_REVISION=<source-sha>` at configure time. A missing
revision is recorded as null. Use clean, identified sources for baselines.

## Research quality run

For the [0.1853 acceptance matrix](../docs/benchmark-acceptance-0.1853.md),
use a fresh directory on local storage. Choose the number of simultaneous
workers to fit your CPU and memory. Each process runs one sequential trial.

```sh
worker=build/bench/benchmarks/gaul_benchmark
python3 -B benchmarks/research.py "$worker" build/research --jobs 10
python3 -B benchmarks/compact.py build/research build/research-input
python3 -B benchmarks/report.py build/research-input build/research-report
python3 -B benchmarks/portability.py check build/research build/research-input build/audit.json
```

Keep the complete directory including `concurrency.json`. The log follows
the seeded schedule regardless of completion order. Paired effects omit
timings in this mode. For serial measurements use
`python3 -B benchmarks/series.py "$worker" build/serial --profile research`
on an idle host and substitute that directory in the analysis commands.

## Continuous integration

GitHub Actions runs the Benchmark Suite in the Release jobs for GCC,
Clang, MSVC x86 and x64 and MinGW-w64 x64, plus the Clang Debug job
with ASan and UBSan. These checks also run before release packaging.
To repeat a job locally, choose a fresh output directory and run
`python ci/verify.py Release --benchmarks --out build/bench-ci` with
Ninja, or `ci\windows.cmd x64 Release --benchmarks --out build/bench-ci`
for MSVC.

The driver checks the core and benchmark tests separately. Download
the job's reports artifact and inspect `reports/benchmarks.xml` for the
suite results. All required tests must run and pass. The CLI smoke
cases cover the minimum sizes of all 11 tasks with seed 185300 and
1000 evaluations. The suite also checks replay, numerical edge cases,
selection and budget accounting. Check the smoke evidence in
`build/reports/benchmark-smoke.json` inside the reports artifact.
CI does not compare runner speeds.

The [Benchmark Suite workflow](../.github/workflows/benchmarks.yml)
accepts Smoke, Regression and Research on manual dispatch. Release
candidates require Regression and an independent Windows binary replay.
See the [portability guide](../docs/benchmark-portability-0.1853.md)
for control data, failure rules and tolerance choices.

## Series and offline statistics

Use the [statistics guide](../docs/benchmark-statistics-0.1853.md)
for the pilot design, exclusion rules and cost estimates. The default
smoke profile runs 25 fixed-budget cases covering all 11 tasks. Each
stage requires a fresh destination.

```sh
python3 -B benchmarks/series.py build/bench/benchmarks/gaul_benchmark build/raw --profile smoke
python3 -B benchmarks/compact.py build/raw build/input
python3 -B benchmarks/report.py build/input build/report
python3 -B benchmarks/portability.py check build/raw build/input build/portability.json
```

Only the first command calls GAUL. To replay the archived pilot with
Python alone, run the report.py command with
`docs/benchmark/0.1853/statistics/input` as its input. Preserve the raw
directory for trace audits. The compact records retain final indicators
and trial checksums but omit individual genomes and front members.

## Binary adapters

Choose `--algorithm ga` with a v1 task and an exact registered length.

| --task | Lengths | Maximized score |
| --- | --- | --- |
| onemax | 32, 64, 128, 256 | Number of ones |
| leadingones | 32, 64, 128, 256 | Length of the initial run of ones |
| royalroad8 | 32, 64, 128, 256 | Eight points per aligned all-one block of eight |
| trap5 | 30, 65, 130, 255 | For each aligned block with u ones, score 5 if u=5, otherwise 4-u |

Historical Royal Road uses gaps and hierarchical rewards. Its results
remain separate. All four adapters support the built-in generator.
Only onemax supports explicit MT19937.

Seed and budget are unsigned 32-bit integers. The default budget is
100000. The default PRNG is builtin. Explicit mt19937 uses a private
stream for seeding, both selections, crossover and mutation. The audit
build checks the global state around the trial and supports test-only
fault injection. Use gaul_benchmark for measurements.

For trap5, change one setting at a time with `--crossover singlepoints`,
`--mutation multipoint` (independent bit flips with probability 1/n)
or `--survival one_parent_survives`. The defaults are `doublepoints`,
`singlepoint` and `parents_die`. See the [paired pilot](../docs/benchmark-binary-0.1853.md).

The population starts at 100. Tournament selection, two-point crossover
(0.9), single-bit mutation (0.1) and PARENTS_DIE follow the examples.
The initial evaluation costs 100 calls and each full generation adds
190. The first call reaching the dimension is a hit. Equal scores keep
the earliest incumbent. The default `--stop fixed` continues after a hit.
Use `--stop target` for a separately identified early-stop trial.

GAUL generates a whole batch before scoring. The callback refuses all
remaining slots after the limit or a failure without calling the objective.
A partial batch can improve the incumbent. Its surviving evaluated prefix
is labelled partial. Generation records identify complete batches only,
with generation zero for completed initialization. At zero budget there
is no population or score. Resource checks sample peak resident memory
every 100 evaluations and at exit, and population size before scoring.
These are in-process checks, without an OS memory reservation.

## Continuous adapters

Select `sphere`, `rosenbrock`, `rastrigin` or `ackley`, dimension 2, 5,
10 or 20 and algorithm `ga`, `de` or `pso`. Use the built-in generator.
Binary operator overrides are unavailable for these tasks.

```sh
python3 -B benchmarks/run.py --worker build/bench/benchmarks/gaul_benchmark \
  --task rosenbrock --algorithm pso --dimension 10 --seed 185310 \
  --budget 100000 --out build/trials/rosenbrock-pso-10
```

For rand/1/bin-v2 only, `--de-f` sets the fixed difference weight
(0 through 2, default 0.8) and `--de-cr` sets the probability for
each coordinate after the forced one (0 through 1, default 0.9).
The ranges are inclusive. F=0 removes the difference term. These
are trial options. The library still accepts its own native parameters.
Each pair enters the configuration hash and the worker command.
Rebuild the worker before using this CLI.

```sh
python3 -B benchmarks/run.py --worker build/bench/benchmarks/gaul_benchmark \
  --task sphere --algorithm de --dimension 20 --seed 185320 \
  --de-f 0.5 --de-cr 0.3 --out build/trials/de-sphere-20
```

See the [F and CR study](../docs/de-parameters-0.1853.md) for the
selection rule and independent validation. The separate
[adaptive DE study](../docs/de-adaptive-0.1853.md) benchmarks jDE, JADE
and SHADE using benchmark_adaptive and checks its fixed configurations
against gaul_benchmark.
The [rotation study](../docs/de-rotation-0.1853.md) uses the same worker
for equal-time and equal-evaluation comparisons of JADE and SHADE.
The [basis study](../docs/de-basis-0.1853.md) evaluates covariance
crossover, adaptive frame selection and partial restarts at equal cost
in objective calls.
The [hidden basis study](../docs/de-recovery-0.1853.md) compares local
curvature probes with accumulated successful steps at the same budget.
The [robustness study](../docs/de-robustness-0.1853.md) uses a separate
worker for noise, step size, periodic updates, automatic frame selection,
deadlines and dimensions through 100D.
The [scaling study](../docs/de-scaling-0.1853.md) compares populations
and cheaper Hessian estimates through one million calls using that worker.

All three minimize raw cost. The first call reaching absolute error at
most 1e-6 defines first_hit and the optional target stop. runs.csv also
reports hit_1e_2, hit_1e_4 and hit_1e_6. The summary describes the strict
target. Repairs count clipped coordinates for GA and DE. The PSO API
exposes neither its clamp count nor its private stream snapshot. Those
measurements are unavailable. A missing value does not imply zero.

Continuous genomes use space-separated coordinates. For the population
digest each member uses comma-separated %.17g coordinates, with spaces
between members. Initial points appear in evaluation order. The PSO
adapter tracks positions in particle order. Diversity is the root mean
square pairwise coordinate distance scaled by domain width. Compare
complete populations at matched checkpoints when interpreting diversity.

Use the [corrected DE pilot](../docs/de-binomial-0.1853.md) for current
comparisons. The [original pilot](../docs/benchmark-real-0.1853.md)
documents the legacy crossover and local solver costs. Rebuild the worker
and library together when changing revisions.

The [standalone comparison](../docs/benchmark-local-0.1853.md) adds
Simplex and next-ascent Hill Climbing at 100000 calls, with one or ten
starts. It uses separate evidence and leaves the v1 matrix unchanged.

## Two-objective trials

Use `--algorithm moga --dimension 30` with `zdt1`, `zdt2` or `zdt3`.
Choose `--survival best_set` (default) or `--survival pareto_set`.
Only the built-in generator and fixed budgets are supported. Example

```sh
python3 -B benchmarks/run.py --worker build/bench/benchmarks/gaul_benchmark \
  --task zdt3 --algorithm moga --dimension 30 --survival pareto_set \
  --budget 10000 --seed 185300 --out build/trials/zdt3-pareto
```

The [ZDT pilot](../docs/benchmark-zdt-0.1853.md) explains the reference
files, indicators and resource stops. A growing Pareto set can reach
the live population cap before 100000 calls. Run both modes separately
at 10000 for a matched comparison. A resource stop exits with code 1.

The [bounded study](../docs/benchmark-zdt-bounded-0.1853.md) adds four
experimental `--survival` choices. All keep 100 survivors. Use `maximin`
for a capped first front or `fronts` for rank and crowding with scalar
parent selection. Use `nsga2_190` or `nsga2` for crowded tournaments with
190 or 100 offspring respectively. These policies are private to the
benchmark. The original matrix and library defaults remain unchanged.

The [fixed-mutation comparison](../docs/benchmark-zdt-hybrid-0.1853.md)
uses 100 or 180 offspring with exactly 10% single-axis mutants per
completed generation. Choose one of these `--survival` profiles.

| Policy | 100 offspring | 180 offspring |
| --- | --- | --- |
| Maximin with scalar tournaments | maximin_100 | maximin_180 |
| NSGA-II | nsga2 | nsga2_180 |
| Crowded tournaments and first-front Maximin | hybrid_100 | hybrid_180 |
| Crowded tournaments and Maximin on the split layer | hybrid_rank_100 | hybrid_rank_180 |

For capped policies, runs.csv includes crossover_children and
mutation_children. These count children created by the two operators,
including any unscored suffix of a partial batch. Only completed
generations are subject to the fraction check. The original `maximin`
and `nsga2_190` profiles still use ten mutants among 190 children.

The [equal-time study](../docs/benchmark-zdt-time-0.1853.md) compares
the four 100-child policies on one CPU and benchmarks a two-dimensional
interval heap for Maximin truncation. Run timed.py alone, then run
time_quality.py and time_report.py on its output. The private timing
worker uses binary traces. Ordinary CLI trials keep their original
selection algorithm, CSV schema and evaluation budgets.

The [scaling study](../docs/benchmark-zdt-scaling-0.1853.md) varies
population size, first-front size and evaluation cost. Run scaling.py
and benchmark_front_cost serially before computing quality and summaries
with scale_quality.py and scale_report.py.

## Reading the result

Choose a new output directory for each attempt, including retries.
A nonzero exit indicates rejection or failure. Check SHA256SUMS before
analysis. An interrupted directory without the inventory is incomplete.

- manifest.json records gaul-trial-v1, the command, limits, platform,
  build and hashes. The seed digest covers the decimal value and LF.
  The configuration digest covers sorted Python JSON with default spacing.
- runs.csv contains the run key, objective calls, first hit, incumbent,
  final population size, diversity (normalized mean pairwise Hamming
  distance for binary genomes), peak
  resources and exit status. Elapsed seconds include process startup and
  event output. The CLI forces one OpenMP thread.
- trace.csv records improvements, checkpoints, completed generations and
  termination. Binary population hashes cover rank-ordered ASCII bit strings
  separated by one space. Stream hashes cover raw GAUL snapshots.
  The built-in format is native. Compare identical representations only.
- summary.csv and report.md describe one attempt. Invalid trials retain
  diagnostic evidence and contribute no performance estimates. Multiple
  seeds and statistical aggregation belong to the analysis stage.
- For ZDT, front.csv retains unique points and multiplicities at checkpoints.
  summary.csv reports both the archive and the last completed survivor
  front. A partial batch changes only the archive. Scalar fields stay empty.
- SHA256SUMS covers every other file. Preserve stderr.txt and events.tmp
  when present. Linux reads worker VmHWM from procfs when available.

For a replay choose a fresh directory and compare trace.csv byte for byte
after excluding observed peak_bytes for ZDT. Also compare front.csv.
Time and memory are observations. On seed 185310 with 64 bits and 100000
calls the first hits were 2584 (builtin) and 2811 (mt19937) on GCC Linux,
MinGW-w64 x64 and MSVC x86/x64. These are replay checks for one instance.
