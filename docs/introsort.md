# Introsort trial for GAUL 0.1852

**Keep Merge Sort as the first integration candidate.** Both candidates
passed 70 of 70 timing checks against GAUL shuffle sort. Merge Sort won
all 20 large sort-only comparisons. Introsort used half as much temporary
array storage on x64. On x86 both arrays cost the same. Production GAUL
continues to use shuffle sort.

## Timing results

Ranges show changes in median time across five builds with direct and
custom ranking. Negative values mean less elapsed time. The final column
compares Introsort directly with Merge Sort within the same runs.

| Workload | Merge vs shuffle | Intro vs shuffle | Intro vs Merge |
|---|---:|---:|---:|
| Sort 1,000 | -96.79% to -93.57% | -96.26% to -92.05% | +11.13% to +45.90% |
| Sort 10,000 | -99.59% to -99.19% | -99.52% to -99.06% | +6.86% to +26.05% |
| OneMax 1,000 × 3 | -62.60% to -34.13% | -62.67% to -33.68% | -9.72% to +1.40% |
| OneMax 10,000 × 3 | -69.75% to -43.08% | -70.62% to -42.23% | -3.76% to +2.59% |

* With 16 and 100 entries, Introsort beat Merge Sort in eight of ten
  sort-only cases at each size. Shuffle won all ten at 16. Both candidates
  beat shuffle in all ten at 100.
* The worst OneMax slowdown against shuffle was 3.17% for Introsort
  (Clang) and 1.78% for Merge Sort (MinGW-w64). Both occurred with 16
  entries, three generations and direct fitness.
* At 1,000 entries Introsort won four of ten complete OneMax comparisons
  against Merge Sort. At 10,000 each won five. Across the ten cases the
  median of the relative differences at 10,000 was -0.05%. The full runs
  do not establish a consistent winner.

### Sort-only medians with direct fitness

All values are microseconds. The [full CSV](introsort.csv) also contains
custom ranking, smaller sizes, full evolution times and p95 in nanoseconds.

| Build | Shuffle 1k | Merge 1k | Intro 1k | Shuffle 10k | Merge 10k | Intro 10k |
|---|---:|---:|---:|---:|---:|---:|
| GCC | 1,537.5 | 95.0 | 107.8 | 212,488.5 | 1,313.5 | 1,578.7 |
| Clang | 1,398.0 | 76.2 | 111.1 | 187,834.3 | 1,519.0 | 1,758.9 |
| MSVC x64 | 1,380.0 | 88.7 | 101.0 | 175,928.2 | 1,170.8 | 1,366.2 |
| MSVC x86 | 2,030.9 | 98.4 | 118.8 | 204,831.6 | 1,651.2 | 1,764.5 |
| MinGW-w64 | 1,508.7 | 95.0 | 107.7 | 183,359.5 | 1,225.2 | 1,434.2 |

### Comparisons and storage at 10,000

| Algorithm | Sort comparisons | OneMax comparisons | Sort bytes x64 | OneMax peak bytes x64 |
|---|---:|---:|---:|---:|
| Shuffle | 37,711,554 | 439,621,960 | 0 | 0 |
| Merge Sort | 129,845 | 933,669 | 80,000 | 152,000 |
| Introsort | 142,765 | 994,532 | 40,000 | 76,000 |

The three-generation run includes four sorts and reaches 19,000 entries.
Introsort switched to HeapSort on one subarray per full run at this size
on every build with both ranking policies. Other measured cases made
zero such switches. No timed case used the shuffle compatibility fallback.

## Implementation

[The study implementation](../tests/sort/intro.h) adapts the supplied
integer example `sort.c` (SHA-256
`3a928a5ef9f527c60d30f847e7e74c7ea57dd72d60f164d835ceef98df17d3fb`).
It keeps median-of-three pivot selection, Lomuto partitioning, recursion
on the smaller partition, iteration on the larger one, and HeapSort at
depth exhaustion. The example uses inclusive endpoints and tests
`right - left > 16`, so insertion sort handles up to **17** elements.
Integer shifts compute twice the floor of log2(N). Sifting is iterative
and computes child indices only for internal nodes.

The example sorts integers in place. Here each integer is a position in
the original rank array. The comparator first uses GAUL's ranking policy
and breaks ties by **input position**, including when IDs are already out
of order. The keys are unique, so strict partition comparison is enough.
After sorting the indices, a cycle walk applies the permutation to the
entity pointers and marks completed positions in the same index array.
This produces stable results at the cost of one integer per entry plus
logarithmic call stack space. It also adds a level of indirection during
comparison. Timings include allocation, index initialization, applying the
permutation and releasing the buffer.

All candidates share the [existing compatibility checks](sort-comparison.md#scope-and-compatibility).
Already ordered arrays need no allocation. A short survivor cutoff can
expose a partially sorted tail. In that case, with nonfinite scores, or
if the temporary array cannot be allocated safely, the dispatcher calls
shuffle before changing the rank order. The worst case of this fallback
remains quadratic. A custom ranking callback must define a pure three-way
order independent of transient ranks and comparison history.

## Correctness

* The contract includes the original 18 numbers, a reversed 17-element
  insertion case, and an ascending sequence rotated left by one position.
  On the rotated input of length 128 each pivot is the second smallest
  remaining key. Fourteen partitions exhaust the depth budget and exactly
  one HeapSort finishes the remaining 100 entries. A separate forced test
  exercises the entire heap path. The original C example was also built
  and run separately with MinGW-w64.
* All five builds passed the expanded contract, including ties, partial
  selection, invalid fitness, extreme callback results, injected allocation
  failure, nested sorts and concurrent sorts on different populations.
  Saved clients reproduced all 14 rank arrays and both OneMax trajectories.
* The Linux S-Lang current and legacy outputs and both 2,001-point traces
  matched. Linux Release with S-Lang passed 52 tests. Five parallel examples
  were skipped as expected. The contract also passed under Clang ASan and
  UBSan.

## Measurements and reproduction

The isolated study extends commit `2260fa8`. All three algorithms were
timed afresh on the [same workloads and build matrix](sort-comparison.md#measurements).
Each compiler ran one discarded warm-up and 30 measured rounds for each
of 18 cases. The order rotates so each algorithm goes first ten times.
The [summary CSV](introsort.csv) covers 8,100 samples in 2,700 rounds on
GCC and Clang in WSL, MSVC x64 and x86, and MinGW-w64 x64 on Windows.
Both ranking policies use identical inputs. The elapsed time change is
100 × (candidate median / shuffle median − 1). Negative values mean less
elapsed time. The p95 is observation 29 of 30. Each candidate must reduce
median sorting time by at least 10% at 1,000 and 10,000 and keep every
full evolution slowdown at or below 5%.

The untimed pass checks operator order, parent bits, survivors, IDs,
scores and genomes. It counts comparisons with a three-way callback as
a proxy for direct fitness. Every timed run checks the final order or best
genome and counts HeapSort switches. The CSV separates internal HeapSort
switches (`heaps`) from compatibility calls to shuffle (`fallbacks`).
Peak bytes count live temporary arrays and exclude stack frames.
The builds shared one Xeon X5675 host and overlapped other checks.
Small differences in full evolution time may reflect scheduling noise.
The results describe a single seed and fitness workload.

Use a fresh build directory per compiler and cmd.exe for redirection
on Windows. The separate --intro mode preserves the previous CSV formats
for --bench, --small, --compare and --recheck.

```sh
CC=gcc CXX=g++ cmake -G Ninja -S tests/sort -B build/intro -DCMAKE_BUILD_TYPE=Release
cmake --build build/intro --target sort_study
ctest --test-dir build/intro -R '^sort_contract$' --output-on-failure
build/intro/sort_study --intro > build/intro-gcc.csv
python3 tests/sort/summarize.py --intro GCC=build/intro-gcc.csv > build/summary.csv
```

For [client replay and S-Lang checks](sort-study.md#reproduce) set
`GAUL_SORT_STUDY=intro` in the environment of the isolated library.
The following commands use an existing matching baseline client directory.

```sh
export GAUL_SORT_STUDY=intro
python3 -B tests/sort/replay.py cmake "$CLIENTS" build/intro
python3 -B tests/baseline/slang.py . build/lang-intro --sort-study
python3 -B tests/baseline/check.py slang build/lang-intro
unset GAUL_SORT_STUDY
```
