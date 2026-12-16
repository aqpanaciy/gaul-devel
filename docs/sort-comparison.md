# Four population sorts for GAUL 0.1852

**Recommend guarded Merge Sort for an integration trial.** It passed all
70 timing checks, preserved the tested order and trajectories, and uses
one third of the explicit heap storage of the qsort adapter. Shuffle remains
the library default. A production change needs a separate decision on
custom callbacks and the compatibility fallback.

## Results

Ranges show percentage changes in median elapsed time relative to shuffle
across five builds and two ranking policies. Negative values mean less time.
The last column counts all required timing checks, including small OneMax runs.

| Algorithm | Sort 1,000 | Sort 10,000 | OneMax 1,000 | OneMax 10,000 | Passed |
|---|---:|---:|---:|---:|---:|
| qsort | -94.52% to -83.81% | -99.34% to -98.39% | -56.15% to -27.13% | -70.55% to -41.75% | 68/70 |
| Merge Sort | -96.78% to -93.28% | -99.55% to -99.22% | -58.68% to -30.72% | -68.92% to -38.12% | 70/70 |
| TimSort | -96.28% to -92.30% | -99.57% to -99.29% | -59.47% to -31.70% | -68.73% to -42.16% | 69/70 |

Merge Sort won all ten sort-only cases at 1,000 and six at 10,000.
TimSort won the other four. Compared directly with qsort at those sizes,
Merge Sort reduced median sort time by 25.66% to 65.81% and TimSort by
29.30% to 59.97%. Shuffle still won eight of ten sort-only cases at 16.
In full OneMax at each large size, Merge Sort and TimSort each won four
cases and qsort won two. A faster sort alone does not predict the fastest
complete run.

### Small populations and repeatability

All three candidates met the large-sort target. The worst evolution
slowdown for Merge Sort was 3.02% with custom ranking on MSVC x86 at 16
entities over three generations. The three failures below all used built-in
fitness. The [additional runs](sort-recheck.csv) repeated both affected
scenarios on all three Windows builds, one process at a time after the
main runs finished. Each repeat had its own warm-up and 30 rounds. The
suffix on the compiler label identifies the repeat.

| Algorithm | Build | N × generations | Main | Repeat 1 | Repeat 2 | Repeat 3 |
|---|---|---:|---:|---:|---:|---:|
| qsort | MSVC x64 | 16 × 3 | +5.91% | +5.49% | +8.23% | +7.06% |
| qsort | MinGW x64 | 16 × 3 | +7.27% | +4.93% | +5.24% | +4.85% |
| TimSort | MSVC x86 | 100 × 100 | +6.72% | -1.27% | -2.13% | -2.23% |

TimSort's initial increase from 33.06 to 35.28 ms did not recur. Its cause
is uncertain. The controls also found qsort above 5% in two of three MSVC
x86 runs at 16. Merge Sort and TimSort passed all 18 extra cases each.
The primary verdicts retain the original samples. Repeat runs used a rebuilt
driver with the same timing loop and a dedicated scenario selector.

### Validation

The three candidates matched all 14 saved ID permutations and both OneMax
trajectories in the existing clients on all five builds. The new sorts also
matched the current and legacy S-Lang logs and both 2,001-point traces.
Each candidate passed 52 tests in Linux Release with S-Lang. Five examples
were skipped as expected (struggle_mp, struggle_mpi, struggle5_forked,
struggle5_mp and struggle5_mpi). The expanded contract passed on all builds
and under Clang AddressSanitizer and UndefinedBehaviorSanitizer. No timed
case needed the fallback.

## Scope and compatibility

This extends the [native qsort study](sort-study.md) at
`51fdf2cdccb982e380c077d120869092e2615d56`. The library and its ABI are
unchanged. Only [the standalone CMake project](../tests/sort/CMakeLists.txt)
links this dispatcher. Do not install its library.

* **Shuffle** is GAUL's bidirectional bubble sort with an initial backward
  pass and a stopping condition based on the number of survivors.
* **qsort** uses the C runtime, an owner pointer and the original position
  to break ties. The C runtime chooses its sorting algorithm.
* **Merge Sort** iteratively doubles the run width and skips ordered joins.
* **TimSort** detects natural runs, reverses strictly descending runs,
  extends short runs by stable binary insertion and merges adjacent runs
  using the run stack, including the fourth-run check. The minimum run
  length is 32 to 64 for N >= 64. Smaller inputs need no heap allocation.
  This implementation uses forward merging with a simplified adaptive
  gallop. After an initial seven consecutive wins, exponential then binary
  search finds a block to copy. Successful long copies lower the threshold.
  Short copies raise it. This is a GAUL-specific implementation.

[Both new sorts](../tests/sort/merge.h) reserve N pointers once, copy
the left run at each join, and prefer the left entry on ties. All three
candidates use the same [preflight](../tests/sort/candidate.c). An ordered
input needs no allocation. If stable_size is below floor((N-1)/2), a full
sort could change the tail, even with stable ties. This case, nonfinite
fitness, unsafe allocation sizes and allocation failure use shuffle before
any rank pointer is written. The fallback can still take quadratic time.

The contract covers the full input permutation, partial selection, signed
zero, nested and concurrent sorts, and an ascending comparator returning
INT_MIN or INT_MAX. Additional fixtures rotate the input independently of
the ID table and compare with C++ stable_sort through 65,537 entries.
Callbacks must provide a pure three-way order independent of the current
rank array. The number and sequence of comparisons change. Callbacks that
draw random numbers or have other side effects remain outside this guarantee.

MinGW can put an import thunk in a constant initializer list. The extended
test exposed this at N=63. GAUL identifies the built-in two-valued comparator
by address. A thunk can send it through the three-way callback path and
leave entries out of order. The test selects each comparator at runtime.
The timing function already used the DLL import directly, verified in the
measured executable. The experiment leaves client code and GAUL unchanged.

## Measurements

The [summary](sort-comparison.csv) contains 360 rows. All four algorithms
were timed again in the same process per build. Every input has one discarded
warm-up and 30 measured rounds with the first algorithm rotating cyclically.
That gives 2,700 rounds and 10,800 measurements. The original two-way results
remain in [sort-study.csv](sort-study.csv). Each reported percentage uses
100 × (candidate median / shuffle median − 1). Negative values mean less
elapsed time. The p95 is observation 29 of 30 in ascending order.

* Each compiler and each ranking policy must reduce sort-only median time
  by at least 10% at both 1,000 and 10,000. Sort times at 16 and 100 are
  informational. No full evolution median may increase by more than 5%.
  Each candidate has 20 sort and 50 evolution checks, evaluated before rounding.
* The inputs, repeats and OneMax parameters follow the [original protocol](sort-study.md#measurements).
  Sorting includes restoring the same input with 65 score levels. The
  sequential 64-bit OneMax experiment uses seed 12345678, best-of-two,
  double-point crossover at 0.9, single-point mutation at 0.1 and dying
  parents. Time includes creation through destruction. Runs use three
  generations at 16, 1,000 and 10,000, plus 100 generations at 16 and 100.
* The two policies are direct fitness and a pure three-way callback.
  An untimed pass with an equivalent counting callback checks operator
  order, parent bits, survivors, ordered IDs, scores and genomes at each
  generation. Counts for direct fitness are estimates from that pass.
  Every timed sample checks the permutation or best genome.
* Five Release builds shared one Xeon X5675 host. GCC 15.2 and Clang 21.1.8
  ran in Ubuntu 26.04.1 WSL with glibc 2.43. Windows builds used MSVC
  19.52.37032 x64 and x86 and MinGW-w64 GCC 16.2 x64. Runs overlapped
  with other builds and checks. Compare algorithms within a row.
  One host, one seed and a single fitness workload limit generalization.

## Comparisons and storage

| Algorithm | Sort 10,000 | OneMax 10,000 × 3 | Sort heap bytes x64 | Peak OneMax heap bytes x64 |
|---|---:|---:|---:|---:|
| Shuffle | 37,711,554 | 439,621,960 | 0 | 0 |
| qsort (Linux) | 120,116 | 858,749 | 240,000 | 456,000 |
| qsort (Windows) | 159,600 | 1,101,986 | 240,000 | 456,000 |
| Merge Sort | 129,845 | 933,669 | 80,000 | 152,000 |
| TimSort | 110,262 | 585,451 | 80,000 | 152,000 |

The first two numeric columns count comparisons. OneMax performs four sorts
and reaches 19,000 entries. Heap counts include live study buffers only.
The x86 sizes are half the x64 sizes. They exclude GAUL population storage,
runtime qsort scratch space and stack frames. TimSort also declares a fixed
65-pair stack of size_t values (1,040 bytes on x64, 520 on x86).

## Reproduce

Follow the [build and client instructions](sort-study.md#reproduce) for a
fresh standalone Release build and the saved baseline clients. Use cmd.exe
for redirection on Windows. The original --bench and --small modes are
still available. Pass multiple LABEL=FILE arguments to combine builds.

```sh
build/study/sort_study --compare > build/run.csv
python3 tests/sort/summarize.py --compare GCC=build/run.csv > build/summary.csv
build/study/sort_study --recheck > build/short.csv
python3 tests/sort/summarize.py --recheck GCC=build/short.csv > build/check.csv
```

For external clients the study DLL reads GAUL_SORT_STUDY on first use
per thread. The default is qsort. The timing program selects each mode
explicitly. Run each S-Lang capture in a fresh directory.

```sh
for algo in qsort merge tim; do
  export GAUL_SORT_STUDY=$algo
  python3 -B tests/sort/replay.py cmake "$CLIENTS" build/study
  ctest --test-dir build/study-all --output-on-failure
  python3 -B tests/baseline/slang.py . "build/lang-$algo" --sort-study
  python3 -B tests/baseline/check.py slang "build/lang-$algo"
done
unset GAUL_SORT_STUDY
```
