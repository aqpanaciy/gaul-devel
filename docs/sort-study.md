# Native qsort study for 0.1852

Reference: `9915885d427b585fc4c7259e7c34828540225bd5`. The library retains
its existing shuffle sort. The experiment is confined to [tests/sort](../tests/sort).
Only that standalone CMake project renames the original sort inside its own
build and links the experimental dispatcher. Do not install its library.

## Provenance

[5d349d6](https://github.com/aqpanaciy/gaul-devel/commit/5d349d6) introduced
the ROADMAP reference to a supplied patch on 2005-08-07. It contains no
attribution for that patch. The disabled quicksort in
[src/ga_qsort.c](../src/ga_qsort.c) is a hand-written implementation.
The source describes different outcomes when tied scores were reordered.
The reachable Git history, local audit copy and 0.1851-0 source archive
yielded no matching patch. The historical [project download page](https://gaul.sourceforge.net/downloads.html)
and public search did not identify it. The SourceForge patch tracker was
unavailable during the search. Authorship and contents remain unverified.
The [candidate](../tests/sort/candidate.c) was written independently.

## Order and safety

* Only the rank array may be permuted. Keep every pointer, original ID,
  winning entity, survivor and tail position identical to the reference.
  Larger finite fitness wins. For equal scores, including signed zeros,
  the lower **input position** wins. Entity ID and pointer address are
  unsuitable tie breakers because the input order can already be ranked.
* The direct path compares fitness. The historical `ga_rank_fitness`
  returns only 0 or 1. A custom GArank must implement a consistent ordering,
  positive for the preferred left entry, zero for ties and negative otherwise.
  The adapter tests the sign without negating INT_MIN. It assumes a pure
  comparator independent of the current rank array. Comparisons change in
  number and sequence. A callback with side effects, random draws, or a
  dependence on transient ranks has no equivalence guarantee.
* The first backward pass fixes one entry. Each further round closes the
  remaining interval from both ends. After k rounds the bounds are
  1+k and N-1-k. If stable_size is below floor((N-1)/2), a partially
  sorted tail can remain. In that case the candidate uses the original
  sort. For N=16 and stable_size=4 on increasing scores the reference
  gives `15 14 13 12 11 4 5 6 7 8 9 10 3 2 1 0`. Forced full sorting
  gives 15 through 0 in descending order. The first four IDs alone
  cannot detect the difference.
* Empty and singleton inputs need no work. Nonfinite fitness, an
  unrepresentable allocation size or allocation failure selects the old
  sort before any rank pointer is written. This preserves existing behavior
  for NaN and infinities without assigning them a new order. Ordered inputs
  skip allocation. Each temporary entry holds the entity, its population
  and its original index. No global current population is used. Only
  test controls and counters are thread-local.
* The contract test compares every stable_size from 0 to N for N=0..40,
  six score patterns and three ranking policies, including ascending order
  with extreme signed comparator results. It checks full stable sorts
  independently, demonstrates the forced-tail mismatch, injects allocation
  failure, exercises invalid scores and sorts a second population inside
  the first qsort callback. Two threads repeatedly sort distinct populations
  with opposite preferences. Concurrent modification of one population
  is outside the experiment.

## Measurements

[Summary CSV](sort-study.csv) records the median, nearest-rank p95 (29th
of 30), comparison counts and peak extra entry bytes. Each pair uses
identical inputs. After one discarded warm-up pair the first implementation
alternates. Elapsed times use steady_clock in nanoseconds. Negative change
means lower elapsed time, computed as 100 × (candidate median / reference
median − 1). The gates use the unrounded medians.

* Sort only: 65 possible scores from the same LCG and seed 12345678 as
  [the baseline](baseline-0.1851.md). Timings include restoring the input
  pointer array for both algorithms. A sample averages 1,000 sorts at 16,
  100 sorts at 100 and one at each larger size.
* Full evolution: sequential 64-bit OneMax with built-in seed 12345678,
  best-of-two selection, double-point crossover (0.9), single-point
  mutation (0.1) and parents dying. Include creation, seeding, evolution
  and destruction. Use three generations at 16, 1,000 and 10,000 and the
  original 100 generations at 100. A separate 100-generation run at 16
  checks sensitivity to duration. Compare within each row.
* The custom timing uses a pure three-way fitness callback. An untimed
  equivalent counting pass measures rank comparisons (including the
  ordered-input scan) and checks the sequence of selection, crossover,
  mutation and evaluation, parent bits, and each generation's ordered IDs,
  scores and bit strings. Built-in rank performs direct comparisons with
  zero callback calls. Counts for that path use the equivalent comparator
  as a proxy. All timed runs check the final permutation or best genome.
* Peak bytes include only live entry arrays allocated by the candidate.
  Shuffle sort uses no entry array. The C runtime's internal qsort scratch
  space, process overhead and normal GAUL population storage are excluded.
  Measurements ran on a Xeon X5675 host with Windows and Ubuntu 26.04 WSL
  sharing CPU resources. Separate compiler runs overlapped. Compare paired
  algorithms within each configuration, especially for submillisecond cases.
  These measurements do not establish a universal crossover size.

## Results and decision

Release measurements on 2026-12-16. The table shows percentage changes in
median time with the default ranking. The first two columns are sort-only
measurements. The last two show complete OneMax runs with 16 entities.
The CSV also covers custom ranking and all other sizes.

| Compiler | Sort 1,000 | Sort 10,000 | 3 generations | 100 generations |
|---|---:|---:|---:|---:|
| GCC 15.2.0 | −90.33% | −98.88% | +2.45% | +1.49% |
| Clang 21.1.8 | −89.37% | −98.93% | +3.61% | +2.38% |
| MSVC 19.52.37032 x64 | −83.88% | −98.22% | **+6.83%** | +3.12% |
| MSVC 19.52.37032 x86 | −89.30% | −98.47% | +4.08% | +2.23% |
| MinGW-w64 GCC 16.2.0 x64 | −86.89% | −98.52% | **+5.73%** | +3.14% |

The 10% sort-time reduction requirement passed at both large sizes with
both ranking policies on all five builds. At 10,000 the reference made
37,711,554 comparisons. The candidate made 120,116 on Linux and 159,600 on
Windows. The explicit temporary array occupied 240,000 bytes
on x64 and 120,000 on x86. During evolution, a sort can involve more
entries than the initial population. Peak entry storage reached 456,000
bytes on x64 and 228,000 on x86.

The full evolution limit of 5% failed for two short default-ranking runs.
For MSVC x64 the median rose from 158.85 to 169.70 microseconds and for
MinGW-w64 from 153.70 to 162.50 microseconds. The additional 100-generation
check stayed within the limit. The longer run exercises the ordered-input
shortcut more frequently as the population converges.
The absolute differences are small and should be rechecked on an idle
machine before tuning thresholds.

All 14 full rank arrays and both OneMax trajectories matched the baseline
on all five builds. Both 2,001-point S-Lang trajectories matched on Linux.
The Linux Release suite with S-Lang passed 52 tests including the contract,
with five expected skips for unavailable or unsupported examples. The
contract also passed under Clang AddressSanitizer and UndefinedBehaviorSanitizer.

**Keep shuffle sort as the library default.** A direct replacement can
alter the tail. The guarded version preserved the observed order but missed
the time limit. A future study could retain shuffle sort for small arrays
and arbitrary user callbacks, use the guarded path only for larger arrays
with built-in fitness, and repeat the same gates. No cutoff has been
validated for production.

## Reproduce

From the repository root, use a fresh directory per compiler. Use the
matching Visual Studio Developer environment on Windows or w64devkit for
MinGW. The study has no effect on a normal `cmake -S .` build.

```sh
CC=gcc CXX=g++ cmake -S tests/sort -B build/study -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build/study --target sort_study
ctest --test-dir build/study -R '^sort_contract$' --output-on-failure
build/study/sort_study --bench > build/main.csv
build/study/sort_study --small > build/small.csv
python3 tests/sort/summarize.py gcc=build/main.csv gcc=build/small.csv > build/summary.csv
```

The large runs can take several minutes. Use cmd.exe redirection on
Windows to keep the CSV in ASCII. For example, from an x64 developer prompt run the following commands.

```bat
cmake -S tests/sort -B build/study64 -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build/study64 --target sort_study
ctest --test-dir build/study64 -R sort_contract --output-on-failure
build\study64\sort_study.exe --bench > build\main64.csv
build\study64\sort_study.exe --small > build\small64.csv
python tests/sort/summarize.py msvc-x64=build/main64.csv msvc-x64=build/small64.csv > build/summary64.csv
```

For order and trajectory replay, CLIENTS is the matching **build**
directory generated by [baseline/capture.py](../tests/baseline/capture.py)
as described in [the reference report](baseline-0.1851.md). Use a default
build for this check, with the same ABI as the clients. The script runs the
old binaries against the study library, requires a changed rank call count
and checks the original ID and OneMax hashes. On Windows choose msvc-x86,
msvc-x64 or mingw-x64. On Linux, also check both S-Lang trajectories
and the built-in regression suite with S-Lang enabled.

```sh
python3 -B tests/sort/replay.py cmake "$CLIENTS" build/study
python3 -B tests/baseline/slang.py . build/study-slang --sort-study
python3 -B tests/baseline/check.py slang build/study-slang
cmake -S tests/sort -B build/study-all -G Ninja -DCMAKE_BUILD_TYPE=Release -DGAUL_SLANG=ON
cmake --build build/study-all --target sort_study library/all
ctest --test-dir build/study-all --output-on-failure
```
