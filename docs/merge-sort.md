# Stable Merge Sort in GAUL 0.1852

**Enable Merge Sort for built-in fitness with the compatibility guards
below. Keep custom ranking on shuffle sort.** The baseline is the
0.1851-0 release. These measurements cover the library implementation
added after `9f60924`, with the callback policy agreed on 2026-12-17.
They supersede the earlier [prototype recommendation](introsort.md).

## Results

Median elapsed time change against shuffle for built-in fitness on a
Xeon X5675 host running Windows and Ubuntu 26.04.1 under WSL. Each OneMax
column covers a complete three-generation run. Negative values mean a
reduction in elapsed time.

| Release build | Sort 1,000 | Sort 10,000 | OneMax 1,000 | OneMax 10,000 |
|---|---:|---:|---:|---:|
| GCC 15.2 | -95.41% | -99.48% | -36.12% | -44.63% |
| Clang 21.1.8 | -95.21% | -99.32% | -49.43% | -57.68% |
| MSVC 19.52 x64 | -94.43% | -99.22% | -26.47% | -38.54% |
| MSVC 19.52 x86 | -94.33% | -99.28% | -31.90% | -44.76% |
| MinGW-w64 GCC 16.2 x64 | -95.10% | -99.49% | -44.31% | -57.93% |

All ten large sort targets passed. At 10,000 the estimated number of
comparisons fell from 37,711,554 to 129,845. Sorting 16 entries alone took
30.54% to 217.68% longer, while sorting 100 took 51.85% to 67.93% less time.
The small sort-only results are informational. No small-array cutoff was
introduced. The measured workload has many ties and a single seed.

### Full evolution and timing variability

The [main run](merge-sort.csv) recorded 5,400 samples in 2,700 paired
rounds. It passed **57 of 60** timing checks. Parallel compiler runs and
other builds shared the host. All three misses involved 16 entities over
100 generations. For those three cases, the median of the individual
paired changes was within 1.14% even though the ratio of the two medians
exceeded 5%. The latter is the acceptance metric. Even the custom path,
which executes the same shuffle passes in both arms, showed a miss.

The [sequential repeats](merge-sort-idle.csv) ran after the builds and
main measurements completed, one process at a time. We repeated all six short
evolution cases per build (16 × 3, 16 × 100 and 100 × 100 with both ranking
policies) three times, using the same binaries, seed, warm-up, 30 rounds,
median calculation and 5% limit. All **90 of 90** checks passed. The worst
increase was 1.88%.

| Build and ranking | Main | Repeat 1 | Repeat 2 | Repeat 3 |
|---|---:|---:|---:|---:|
| MSVC x86 built-in | +12.07% | +0.30% | +0.28% | +0.46% |
| MinGW-w64 built-in | +5.55% | +0.46% | +0.37% | +0.21% |
| MinGW-w64 custom | +6.84% | +0.07% | +0.15% | +0.14% |

The integration decision uses the sequential runs for all short evolution
cases and the main run for the large cases. The initial misses are
consistent with host contention. Their exact cause is unproven. Both
datasets retain their own verdicts. The custom path has no sort speed
target and no temporary buffer. In a 10,000-entry three-generation run,
it retained all 439,621,960 comparisons.

### Local acceptance

The five normal Release builds each passed the 51 baseline checks with
the reviewed header changes. These include installed interface and layout,
exports, saved population continuation, full ID sequences and both OneMax
traces. Existing clients also replayed against the new libraries. Autotools
passed 53 baseline checks. Both 2,001-point S-Lang trajectories matched
their original logs and hashes. The ordinary suites retained the strict
Simplex comparisons.

Clang ASan/UBSan initially timed out on `struggle3` under load. It passed
individually in 23.70 s, then the full verification including `sort_contract`
passed in a fresh build with the same 25 s example timeout. CMake reported
the expected five skips on default Linux and nine on Windows.
The OpenMP configuration passed with seven expected skips.

## Selection and compatibility

[sort_population](../src/ga_qsort.c) now tries stable bottom-up Merge Sort
for the exact built-in `ga_rank_fitness` function. It compares fitness
directly in descending order and prefers the left entry on ties. It only
permutes `entity_iarray`. The ID table, entities, public signatures, ABI
and serialized formats are unchanged. No public setting is required.

| Input | Path |
|---|---|
| Fewer than two entries | Return immediately |
| Any custom GArank | Historical shuffle passes, with no comparator preflight |
| stable_size below floor((N-1)/2) | Shuffle to preserve the partially ordered tail |
| Nonfinite fitness, unrepresentable size or unavailable scratch space | Shuffle before any permutation |
| Remaining input already ordered | Return without allocating |
| Remaining unordered input | Iterative stable merge |

The first backward shuffle pass fixes one position. Each additional round
closes the remaining interval by two. With a smaller cutoff, a full stable
sort can preserve the survivors yet change the discarded tail. For instance,
with 16 increasing scores and four survivors the required ID sequence is
`15 14 13 12 11 4 5 6 7 8 9 10 3 2 1 0`.

Each join skips runs already in order. Only the left run needs a copy.
The largest possible left run is the greatest power of two strictly below
N. A single fallible allocation of that many pointers is local to the call.
The algorithm takes O(N log N) time with O(N) auxiliary storage for a full
merge. The historical fallback retains its quadratic worst case. On x64
the buffer at N=10,000 is 65,536 bytes, down from 80,000 in the prototype.
The three-generation run reaches N=19,000 and peaks at 131,072 bytes.
Both figures halve on x86.

## Verification

* The normal CMake `rank_arrays` test runs the public API against all 14
  fixtures in the [unchanged release manifest](../tests/baseline/expected.tsv).
  It verifies the full ID permutations, duplicates and callback counts.
  The original clients also check both 101-point OneMax traces.
* The isolated `sort_contract` test checks the integrated functions against
  the preserved shuffle implementation. Cases include all cutoffs up to
  N=40, ties with reordered input, signed zeros, nonfinite fitness, forced
  allocation failure, ordered inputs and runs up to 65,537 entries.
  A custom comparator records both arguments of every comparison at two
  cutoffs. The test compares the exact sequence and checks nested and
  concurrent calls on separate populations. The sanitizer job now includes
  this test in addition to the normal library checks.
* The [standalone study](../tests/sort/CMakeLists.txt) compiles the library
  source in the test dispatcher to access its private functions and intercept
  buffer allocation. The release library has no dispatcher, counters or
  test exports. The driver invokes the same merge and shuffle routines as
  production. It excludes the common logging wrapper. The historical
  `merge` study mode remains the prototype with three-way callbacks.

## Timing protocol

Use the [original workloads](sort-comparison.md#measurements) on five
Release builds with 16, 100, 1,000 and 10,000 entities and two ranking
policies. Restore identical inputs before each sort. Use seed 12345678,
64-bit OneMax, three generations at 16, 1,000 and 10,000 and 100 generations
at 16 and 100. Alternate the first algorithm after one discarded warm-up.
Report the median and the 29th sample in ascending order (p95) of 30 rounds.
The change is 100 × (integrated median / shuffle median − 1). Negative values
mean less elapsed time.

Only built-in fitness must reduce median sort time by at least 10% at
both large sizes. Custom sort rows are marked `compatibility` and must
show matching comparison counts, zero scratch allocations and shuffle on
every call. Both ranking policies retain the 5% maximum slowdown for every
complete evolution case. The suite has 10 speed requirements for sorting
and 50 timing requirements for evolution. All other sort rows are diagnostic.

The instrumented pass checks operator order, parent bits, survivors, IDs,
scores and genomes. Direct comparisons use the equivalent counting comparator
in a separate untimed run. Each timed sample checks the permutation or best
genome and verifies the path counters. The `fallbacks` column includes all
custom shuffle calls. A built-in sort may skip allocation if already ordered.
Peak bytes cover live temporary pointer arrays only.

## Reproduce

From the repository root, use a fresh directory per build and a matching
compiler environment. On Windows use cmd.exe for redirection.

```sh
CC=gcc CXX=g++ python3 ci/verify.py Release --out build/verified
CC=gcc CXX=g++ cmake -G Ninja -S tests/sort -B build/study -DCMAKE_BUILD_TYPE=Release
cmake --build build/study --target sort_study
ctest --test-dir build/study -R '^sort_contract$' --output-on-failure
build/study/sort_study --integrated > build/main.csv
python3 tests/sort/summarize.py --integrated GCC=build/main.csv
build/study/sort_study --integrated-small > build/short.csv
python3 tests/sort/summarize.py --integrated-small GCC-1=build/short.csv
```

For old binaries, use the matching client directory from the
[0.1851-0 baseline](baseline-0.1851.md). The last argument points to the
ordinary CMake binary directory.

```sh
python3 -B tests/sort/replay.py cmake "$CLIENTS" build/verified/build --production
python3 -B tests/baseline/slang.py . build/lang
python3 -B tests/baseline/check.py slang build/lang
CC=clang CXX=clang++ python3 ci/verify.py Debug --sanitize --out build/san
```
