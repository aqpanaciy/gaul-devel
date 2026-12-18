# Binary tasks and Trap-5 pilot (6.3)

The [runner](../benchmarks/README.md) implements the four v1 binary
objectives in the [matrix](benchmark/0.1853/matrix.json). Maximize the
raw score. The unique optimum is all ones. Report error as length minus
the highest score seen, including partial batches. MT19937 remains an
explicit OneMax option. Only the built-in generator runs the other tasks.

## Correctness and release replay

The C tests enumerate every eight-bit input for OneMax, LeadingOnes
and Royal Road and every five-bit Trap block. They check complete and
partial blocks, malformed strings and both extremes at registered sizes.
The CLI tests independently score recorded incumbents and reject unsupported
pairs. The audit worker also reports rank zero separately from the earliest
incumbent. Equal fitness can yield different genomes for these two records.

At seed 12345678, n=64 and 19100 calls, both OneMax sequences matched
all 101 generation, score and genome lines from the 0.1852-0 archive
on GCC Linux, MinGW-w64 x64 and MSVC x86/x64. The test hashes normalize
line endings to LF and omit the example banner and footer. The regular
worker keeps the suite trace unchanged.

A fresh [release pilot](benchmark-release-0.1852.md) replay with this
library reproduced all 430 deterministic trials and the full trace.
The four historical Royal Road variants use 16 eight-bit blocks separated
by seven ignored bits per block. A perfect block scores a bonus at level
zero. Adjacent aligned groups of 2, 4, 8 and 16 complete blocks earn
further bonuses. Each occupied level contributes 1 plus 0.3 per additional
match. Partial blocks earn 0.02 per one up to four and lose 0.02 per
excess one for counts five through seven.

An independent integer-hundredths calculation matched all 5527 recorded
scores within 1e-12 after the exact trace check. The counts were 1420 for
royalroad, 1371 for royalroad_bitstring, 1386 for the mutation probability
demo and 1350 for steady state. These historical controls have different
objectives from royalroad8. Keep their results separate.

## Trap-5 design

GCC 15.2.0 Release (-O3 -DNDEBUG), WSL2, single thread, working tree
based on 7b7adcaa219c360fb7eb1e365a558b19df9227a3 with the 6.3 changes.
The worker SHA-256 was
`b86dc816c2ab39765e459bb94a1bd2646718bf2e2a1b49607368ca45bd57baee`
and the library SHA-256 was
`6103ae8835a3a34c76009ed3ab076a1fabffd59c20ec9404749c95736168c765`.

Run all four sizes with the regression seeds 185310 through 185319.
Reserve the research seeds for independent confirmation. Each run uses
100 individuals, 100000 calls, tournament selection and fixed cost.
Each comparison changes one factor. All four initial ranked population
hashes must match within each length and seed. The streams can diverge
after initialization.

| ID | Difference from base |
| --- | --- |
| base | Two-point crossover at 0.9, single flip mutation at 0.1, parents die |
| cross | One-point crossover |
| mutation | Independent flips with probability 1/n in each mutation offspring |
| elite | One parent survives |

## Results

Each cell gives median best error and hits out of ten. Lower error is better.

| Bits | Base | One point | Independent flips | One survivor |
| ---: | ---: | ---: | ---: | ---: |
| 30 | 1 (3) | 1 (5) | 1 (2) | 1 (3) |
| 65 | 3.5 (0) | 6 (0) | 3.5 (0) | 4 (0) |
| 130 | 15 (0) | 15 (0) | 14 (0) | 14.5 (0) |
| 255 | 31.5 (0) | 37 (0) | 33 (0) | 32.5 (0) |

All 160 trials consumed the full budget (16 million calls). A second
execution reproduced all 160 trace files byte for byte. Of 147 misses,
every final population had zero pairwise Hamming diversity. Every best
genome contained only 00000 and 11111 blocks. The 2094 zero blocks
account for the entire error. A single bit flip from either block reduces
its score. The last incumbent improvement among misses occurred at a
median of 6553 calls and at most 76285 calls. This evidence points to
stagnation at local optima. The final diversity alone cannot date the
loss of diversity or establish that a longer budget would never help.

At 255 bits, one-point crossover lost nine pairs and tied one.
Its median paired error increase was 5 (95% bootstrap interval 2.5 to 9).
Independent flips increased paired error by 2.5 (0.5 to 5).
One survivor increased it by 3 (-1 to 4.5). These are medians of
within-seed differences. Subtracting the marginal medians gives a different
statistic. No variant consistently improved the baseline across lengths.
Keep the defaults pending independent confirmation.

[Run details](benchmark/0.1853/binary/trap-runs.csv) and
[paired summaries](benchmark/0.1853/binary/trap-summary.csv) include
matched populations, first hits, improvements, block counts and diversity.
Wins mean lower error. The percentile intervals use 10000 paired bootstrap
resamples with Python random.Random(631853), nearest ranks 250 and 9750.
Ten pairs per comparison and multiple exploratory comparisons limit inference.
The replay uses the same seeds and adds no independent samples.

## Reproduction

Build the [benchmark targets](../benchmarks/README.md) and install GAUL
to a private prefix. Use fresh output directories. Run from the repository
root with PREFIX pointing to the installation and REF to the verified
release-1852-v1 extraction.

```sh
ctest --test-dir build/bench -R benchmark_ --output-on-failure
python3 -B tests/benchmark/pilot.py "$PREFIX" build/legacy --release-1852
python3 -B tests/benchmark/summary.py build/legacy --reference "$REF"
python3 -B benchmarks/binary/check_legacy.py build/legacy/trace.csv
python3 -B benchmarks/binary/trap_study.py build/bench/benchmarks/gaul_benchmark build/trap
cmp build/trap/trap-runs.csv docs/benchmark/0.1853/binary/trap-runs.csv
cmp build/trap/trap-summary.csv docs/benchmark/0.1853/binary/trap-summary.csv
```
