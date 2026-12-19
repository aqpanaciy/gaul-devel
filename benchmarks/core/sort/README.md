# K2 · Sorting and survival

This private CMake project replays the Merge Sort experiments from
`GAUL-merge-study.zip` at library revision `e6358f3`. The source archive
SHA-256 was `3512320a12346f6f062efa7c02a0f9349e22799b36129c15d21df4aabe8cfdea`.
The [study report](../../../docs/benchmark-core-k2-0.1853.md) explains
the findings and limitations. The default GAUL build never includes
these substitutions. Do not install the study DLL or use it for clients.

## Build and reproduce

Use Python 3.9+, CMake 3.20+, Ninja and matching C and C++ compilers.
Run from the root in a fresh directory per build and architecture.
On Linux select `CC=gcc CXX=g++` or `CC=clang CXX=clang++` in the
environment. On Windows use the appropriate developer prompt or
w64devkit and replace `python3` with `python`. Use a sequential
configuration without MPI or OpenMP.

```sh
cmake -S benchmarks/core/sort -B build/k2-gcc -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake -S benchmarks/core/sort -B build/k2-policy-gcc -G Ninja -DCMAKE_BUILD_TYPE=Release -DK2_SURVIVAL=ON
cmake --build build/k2-gcc --parallel 4
cmake --build build/k2-policy-gcc --parallel 4
ctest --test-dir build/k2-policy-gcc --output-on-failure --no-tests=error
python3 -B benchmarks/core/sort/measure.py gcc build/k2-gcc build/k2-policy-gcc results
python3 -B benchmarks/core/sort/measure.py gcc build/k2-gcc build/k2-policy-gcc results --repeat
```

The build labels are gcc, clang, x86, x64 and mingw. Use the same
compilers for both passes. Run the repeat on one build at a time.
Collect all five folders and their matching repeat folders under
`results/`. Keep the library SHA used on all hosts. To measure only one
part of the protocol use `sorting full`, `sorting partial`, `sorting blocks`,
`sorting keys`, `cycle 1000` or the policy build's `survival time`.
The additional `sorting partial-small` command repeats only sizes below
10000. It is for recovery of the original single-call pilot.

```sh
python3 -B benchmarks/core/sort/analyze.py results combined --revision "$(git rev-parse HEAD)" --html comparison.html
```

For offline replay use the checked-in gzip file and a new destination.
This requires only the Python standard library. The test verifies file
hashes, regenerates the summary and exercises invalid measurements.

```sh
python3 -B benchmarks/core/sort/test_analysis.py
python3 -B benchmarks/core/sort/analyze.py docs/benchmark/0.1853/core/k2/measurements.json.gz replay --html replay.html
```

## Contracts

The study compiles the original private merge and shuffle kernels
directly from `src/ga_qsort.c`. The reference dispatcher counts calls
and allocations and omits the surrounding verbose log. The probes in
`tests/survival` expose the real serial post-evaluation boundary.
An additional hook in the policy build samples the entry and exit of
sorting. The phase before sorting includes parent removal or rescoring
and exclusion of failed evaluations. The phase after sorting includes
policy-specific protection and trimming. The policy timer excludes
fixture setup, result checking and final destruction.

Every full sort must reproduce a descending stable pointer order.
Partial sorts use a separate reference pass that preserves the
historical forward and backward sweeps. Validation checks the whole
tail as well as the stable prefix. For default ranking and finite
scores, the merge guard requires `stable_size >= (size-1)/2` with
integer division. An already sorted array returns before allocation.
Nonfinite scores, custom ranking, insufficient cutoff and workspace
failure must take the historical path. Tests include signed zero,
NaN, both infinities, small odd and even sizes, allocation failure and
cache growth failure. The large contract checks 3333, 4998, 4999 and
5000 at N=10000. Timed partial trials use N/3 and the common fallback.
Candidate comparisons below the guard are correctness checks only.

The isolated alternatives preserve ties when reversing equal runs,
seed merging with insertion blocks, count exact scores, retain a
thread-local buffer or combine reversal, counting, blocks of 16 and
reuse. Integer buckets cover [0,255] starting at N=128. From N=512
a 256-slot hash table allows 96 distinct finite doubles. Rejected
probes fall back before modifying the array. The buffer is released
between batches and at the end of each cycle.

The six policies operate on N parents and 1.9N children. Parents start
ranked. RESCORE_PARENTS adds 100 to each parent's score. For the two
vector policies the first 1.5N tags form a trade-off front and all
other tags are dominated. BEST_SET_SURVIVE protects both unique
objective winners. PARETO_SET_SURVIVE keeps the entire front. The
oracle verifies the pre-trim rank array, survivor order, cleared tail,
live and retired IDs, fitness and rescore count. For each policy the
custom three-way comparator must see the exact ordered sequence of
argument pairs. This path has no speed threshold.

Full-cycle comparisons run three generations of 64-bit OneMax with
the K1 operators and PARENTS_DIE. An untimed replay compares generation
IDs in rank order, scores, chromosome words, evaluation and selection
events and parental genomes before measuring each seed. Timed trials
must reproduce the best genome and sort count. Standalone sorting
costs include restoring the original pointer array. Each batch checks
the order again after timing. Sorting throughput and end-to-end times
have different denominators.

## Evidence format

The independent `gaul-core-k2-v1` archive stores raw CSV strings per
build, series and experiment, plus compiler metadata and policy checks.
The optional single-call pilot is excluded from all timing summaries.
Use the tuple (series, build, group, case, n, keys, seed, round, mode)
as the measurement identity. In the raw CSV the group identifies the
file and the case is the input pattern, policy or OneMax. The order
fingerprint covers the entire sorted input or the ordered survivors.
Cycle identity uses the best genome and preflight event count.
Heap values are peak requested workspace bytes. A warmed reuse mode
may make zero timed allocations. A zero heap count excludes stack space.

Each experiment has five seeds, one warm-up round and six measured
rounds with rotating method order. The sort timer reports nanoseconds
per call averaged over max(1, floor(10000/N)) calls. The survival and
evolution timers cover a single invocation. The summary shows median
time across five per-seed medians, their range, the ratio of medians
and the paired gain. For paired gain take the median candidate/reference
time ratio over six matched rounds, then the median over seeds and
compute 100 times one minus that ratio. Wins count seeds with ratio
below one. The survival share divides total sorting time by total
survival time within a cell. Repeated rounds are correlated. Five seeds
support descriptive comparisons only.
