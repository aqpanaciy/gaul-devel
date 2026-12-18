# K1 · Scaling sequential evolution

This study measures cost at fixed work. It uses a separate CMake entry
point and a separate `gaul-core-k1-v1` schema. The quality runner, its
budgets and all v1 readers are unchanged. Only the private study builds
use the generated translation units. Never install a study library.

## Reproduction

Run from the repository root with Python 3.9+, CMake 3.20+ and Ninja.
Use an x64 developer prompt for MSVC. Use a fresh build tree per toolchain.
Build all four Release configurations before collecting times.

```sh
for m in clean phases counts trace; do
  cmake -S benchmarks/core -B build/k1/$m -G Ninja -DCMAKE_BUILD_TYPE=Release -DMODE=$m
  cmake --build build/k1/$m --parallel 4
done
python3 -B benchmarks/core/test_core.py build/k1
python3 -B benchmarks/core/run.py build/k1 results/gcc --revision "$(git rev-parse HEAD)"
python3 -B benchmarks/core/report.py report results/gcc
```

```bat
for %m in (clean phases counts trace) do cmake -S benchmarks/core -B build/k1/%m -G Ninja -DCMAKE_BUILD_TYPE=Release -DMODE=%m
for %m in (clean phases counts trace) do cmake --build build/k1/%m --parallel 4
python -B benchmarks/core/test_core.py build/k1
for /f %r in ('git rev-parse HEAD') do python -B benchmarks/core/run.py build/k1 results/msvc --revision %r
python -B benchmarks/core/report.py report results/msvc
```

Use `--quick` for populations 100 and 1000. Select a single run with
`--size 10000 --generations 30 --mode phases --seed 12345678`.
The optional follow-up below repeats a time-limited cell. Keep the
original data. Run both modes on each host with the same build and path,
then collect both sets of results on one host. The last command checks
matching final outcomes and generation digests and creates the combined
[report](../../docs/benchmark/0.1853/core/k1/report.md). Replace `gcc` with
`msvc` and use the Windows Python interpreter for that host.

```sh
for m in clean phases; do
  python3 -B benchmarks/core/run.py build/k1 results/$m/gcc --revision "$(git rev-parse HEAD)" --size 50000 --limit 150 --mode $m
done
python3 -B benchmarks/core/report.py combined results/gcc results/msvc --retry results
cd combined && sha256sum -c SHA256SUMS
```

## Protocol

Each process seeds the built-in generator and runs 64-bit OneMax with
best-of-two selection, double-point crossover at 0.9 and single-point
mutation at 0.1. Darwinian survival uses PARENTS_DIE. The worker always
requests the full generation count. For the selected multiples of 100,
each generation produces 1.8N crossover children and 0.1N mutants.
The evaluator counts calls including the N initial individuals. An
unexpected population size, early termination or call count fails validation.

- **clean** measures the public API from seeding through extinction with
  a monotonic clock. The timer excludes process startup, peak RSS sampling
  and printing. The evaluator counts actual calls in every build.
- **phases** adds seven non-overlapping intervals in a generated copy of
  `ga_optim.c`. Creation includes seeding the generator and setting parameters.
  The population starts empty. Fill includes chromosome allocation and
  randomisation. Initial scoring and ranking precede the first generation.
  Crossover and mutation each include selection and allocation. Offspring
  scoring precedes survival, which includes parent retirement, ranking and
  trimming. Extinction destroys the final population. Residual time is
  the instrumented total less these nine intervals, including loop control,
  logging checks, best-result extraction and timer overhead. It is not
  the difference between two process times.
- **counts** records successful ID searches, inspected slots, shifted
  pointers and rank removals including extinction in a generated copy of
  `ga_core.c`. Slots are inferred from the successful zero-based index
  plus one. Shifts are logical assignments. The counters can inhibit
  elimination of unused work. Each run also records peak resident bytes
  via VmHWM on Linux or PeakWorkingSetSize on Windows.
- **trace** records a rolling 64-bit fingerprint over ordered chromosome
  words and fitness and another over the generator state after initial
  ranking and after each generation. These checks cover the tested
  little-endian hosts. They omit IDs and parent event details reserved
  for K5. The other modes compare the final best genome, score, population
  size, generation count and evaluation count without collecting snapshots.

Each mode gets one warm-up process. The three seeds in the short series
alternate clean and instrumented order at each size through 20000.
The counting and trace samples through 10000, the 30-generation series
and the large probes use the first seed only. Above 20000 impose 1 GiB
of address space on Linux or committed process memory on Windows and
a 60 s wall limit including startup. A clean timeout skips its paired
phase run. Do not substitute the cutoff for a duration. Unexpected
exits are preserved in raw.jsonl and fail the report.

The manifest records the library revision supplied by the caller, binary
hashes, compiler, host, matrix and commands. Join CSV files by trial ID
within a build. Times are milliseconds except elapsed seconds for timeouts.
Phase rows aggregate invocations per process. Summary ratios compare each
mode to clean on the same seeds. The paired ratio takes the median after
division. The ratio of medians divides after aggregation. Doubling ratios
require the same seeds and generation count. The small pilot supports
ranges and medians only. No timing threshold applies.
