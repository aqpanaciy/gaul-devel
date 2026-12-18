# Running a GAUL trial

Enable the optional target with CMake 3.20 or newer. Use Python 3.9+
with its standard library. The C worker owns one sequential population
and all objective calls. The Python CLI checks the
[pilot matrix](../docs/benchmark/0.1853/matrix.json), reserves the directory,
runs one worker and writes [suite](../docs/benchmark-suite.md) artifacts.

```sh
cmake -S . -B build/bench -DGAUL_BUILD_BENCHMARKS=ON -DCMAKE_BUILD_TYPE=Release
cmake --build build/bench --target gaul_benchmark benchmark_audit benchmark_binary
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

## Reading the result

Choose a new output directory for each attempt, including retries.
A nonzero exit indicates rejection or failure. Check SHA256SUMS before
analysis. An interrupted directory without the inventory is incomplete.

- manifest.json records gaul-trial-v1, the command, limits, platform,
  build and hashes. The seed digest covers the decimal value and LF.
  The configuration digest covers sorted Python JSON with default spacing.
- runs.csv contains the run key, objective calls, first hit, incumbent,
  final population size, normalized mean pairwise Hamming distance, peak
  resources and exit status. Elapsed seconds include process startup and
  event output. The CLI forces one OpenMP thread.
- trace.csv records improvements, checkpoints, completed generations and
  termination. Population hashes cover rank-ordered ASCII bit strings
  separated by one space. Stream hashes cover raw GAUL snapshots.
  The built-in format is native. Compare identical representations only.
- summary.csv and report.md describe one attempt. Invalid trials retain
  diagnostic evidence and contribute no performance estimates. Multiple
  seeds and statistical aggregation belong to the analysis stage.
- SHA256SUMS covers every other file. Preserve stderr.txt and events.tmp
  when present. A multiobjective front file is outside the binary profiles.

For a replay choose a fresh directory and compare trace.csv byte for byte.
Time and memory are observations. On seed 185310 with 64 bits and 100000
calls the first hits were 2584 (builtin) and 2811 (mt19937) on GCC Linux,
MinGW-w64 x64 and MSVC x86/x64. These are replay checks for one instance.
