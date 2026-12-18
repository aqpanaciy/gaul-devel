# Binomial DE correction and paired replay (6.4.1)

## Crossover contract

At d05763b all eight binomial paths in [ga_de.c](../src/ga_de.c) forced
one random coordinate, then flipped a fair coin on the same coordinate
before advancing. The final coordinate of the cyclic traversal was never
visited. In two dimensions the starting coordinate was the only possible
change. The rand-to-best branches could apply their additive update twice.
Changing CR from zero to one produced identical Rosenbrock traces at
2D and 20D with seed 185310 and 100000 calls.

The shared binomial loop now applies the donor once at the random start.
Each remaining coordinate is visited once in cyclic order with an
independent probability CR. At CR=0 only the forced coordinate is selected.
At CR=1 all coordinates are selected. Values can still equal the target
when the donor happens to match it. In one dimension the only coordinate
is forced. The loop consumes D-1 probability words even at the endpoints.
Donor selection, weighting and the order of addition within each coordinate
are preserved. Invalid binomial pair counts and populations without enough
distinct donors are rejected before selection. NaN is outside [0,1].

This covers best and rand with one to three difference pairs and
rand-to-best with one or two pairs. The exponential crossover path and
public API are unchanged. Existing binomial runs can change with the
same seed. Rebuild the library and benchmark worker together.

## Regression evidence

[test_de](../tests/test_de.c) builds independent masks using raw PRNG
words and checks every trial coordinate against exactly representable
donor arithmetic. It checks the next random word after each generation.
There are 96 cases across eight strategies, dimensions 1, 2 and 11,
and CR values 0, 0.25, 0.75 and 1. The original implementation failed 58
cases across all eight strategies. The corrected version passed all 96.
Separate Rosenbrock probes at CR=0 and CR=1 now differ in both dimensions.

A second implementation in a temporary checkout retained the original
eight formulas, advanced each index before the optional update and used
random_boolean_prob(CR). It matched all 256 lines from the shared loop.
The [original reference](../tests/testout/test_de.out) remains intact.
The [corrected reference](../tests/testout/test_de_binomial.out) keeps
all 128 exponential lines, all strategy headings and initial scores.
Only 96 binomial progress and final lines changed. The regression runner
requires the complete corrected output after line-ending normalization.

## Paired pilot

Repeat the [6.4 design](benchmark-real-0.1853.md) with the same four tasks,
dimensions 2, 5, 10 and 20, seeds 185310 through 185319 and 100000 calls
per run. GA and PSO keep their original IDs. DE uses rand/1/bin-v2 with
F=0.8 and CR=0.9. The original configuration requested 0.9 but ignored it.
Both runs use clipping. This experiment measures the combined effect of
correct traversal and using the requested probability.

All 480 initial population digests matched their original controls.
The 320 GA and PSO traces matched the 6.4 controls byte for byte.
A repeat of all 480 corrected runs reproduced the traces and compact
tables exactly. The local solver cost probe also matched. Each series
used 48 million objective calls. Concurrent trials exclude timing comparisons.

| DE hits out of 160 | Original | Corrected |
| --- | ---: | ---: |
| Error <= 1e-2 | 100 | 109 |
| Error <= 1e-4 | 90 | 97 |
| Error <= 1e-6 | 80 | 90 |

At 1e-6, 70 pairs succeeded in both versions, 20 gained a hit on
Rosenbrock (all 2D and 5D cases) and 10 lost a hit on Ackley (all 10D
cases). The unchanged GA and PSO controls scored 95 and 109 hits.
Rosenbrock 10D improved from a median error of 3.886 to 0.00612.
At 20D every function had higher median error after correction.

| 20D task | Original median error | Corrected median error |
| --- | ---: | ---: |
| Sphere | 0.00000518 | 0.778 |
| Rosenbrock | 24.01 | 479.04 |
| Rastrigin | 77.63 | 156.32 |
| Ackley | 0.02183 | 6.726 |

At 20D the expected number of distinct donor coordinates changes from
1 + 18/2 = 10 to 1 + 19*0.9 = 18.1. Across all dimensions the number
of clipped DE coordinates increased from 1141373 to 4888925. This
suggests testing smaller CR and F values on independent tuning seeds.
The pilot cannot isolate the cause of the 20D loss or establish a
universal parameter choice. Keep the 100 research seeds reserved.

[Trials](benchmark/0.1853/de-binomial/real-runs.csv) record first hits.
[Summaries](benchmark/0.1853/de-binomial/real-summary.csv) record hit
counts and medians. [Paired results](benchmark/0.1853/de-binomial/paired.csv)
give corrected minus original errors by seed. Negative favors corrected.
The percentile intervals use 10000 resamples of the ten pairs per cell,
Python random.Random(641853), nearest ranks 250 and 9750. Treat them as
exploratory. Repeated runs add no independent observations.

## Reproduction

The measurements used GCC 15.2.0 Release in WSL2, working tree based on
d05763b7fdc1beb206cf213298e0be35ef2bd516 with the 6.4.1 changes.
Library SHA-256 `e19cba051c37922abadee2399e29173d26d5de7199adc3db8a73da6bf0bde764`.
Worker SHA-256 `152d59ed38fcc1aec47b450ee0413ba0ca7a63beae5ece204c5e140b9faeccda`.
Use a fresh build and output directory for each replay. Exact floating-point
comparison assumes the same toolchain and math library.

```sh
cmake -S . -B build/de -DCMAKE_BUILD_TYPE=Release -DGAUL_BUILD_BENCHMARKS=ON
cmake --build build/de -j 4
ctest --test-dir build/de --output-on-failure
python3 -B benchmarks/continuous/study.py build/de/benchmarks/gaul_benchmark build/new --jobs 3
python3 -B benchmarks/continuous/compare_de.py build/new/real-runs.csv build/new/paired.csv
ref=docs/benchmark/0.1853/de-binomial
(cd "$ref" && sha256sum -c SHA256SUMS)
for file in real-runs.csv real-summary.csv paired.csv
do
    cmp "build/new/$file" "$ref/$file" || exit 1
done
```
