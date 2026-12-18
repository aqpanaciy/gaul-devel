# NSGA-II and Maximin hybrids on independent ZDT seeds

Step 6.5.2 controls the mutation share that varied in the
[bounded pilot](benchmark-zdt-bounded-0.1853.md). The new seed block
185600–185609 is disjoint from the previous 185200–185209 pilot.
Both stages use the same [frozen ZDT references](benchmark-zdt-0.1853.md).
The benchmark adds no public library API.

## Design

Keep 100 survivors and all of the earlier variation operators. Every
complete batch consists of 90% children from paired blend crossover
and 10% single-axis Gaussian mutants. This fraction counts children
created by each operator, including mutations subsequently clipped.
A batch of 190 would need 171 crossover children. We chose 180 so both
sizes use whole pairs and both checkpoints end on complete generations.

| Batch | Pairs | Mutants | Generations at 10000 / 100000 | Peak individuals |
| ---: | ---: | ---: | ---: | ---: |
| 100 | 45 | 10 | 99 / 999 | 200 |
| 180 | 81 | 18 | 55 / 555 | 280 |

After 100 initial evaluations, the two checkpoints contain 8910 and
89910 crossover children plus 990 and 9990 mutants respectively.
The worker checks the cumulative callback counts at each generation.
The collector verifies the actual counts and population bounds.
The two budgets are observations on the same trajectory.

| Family | Parent tournament | Survival |
| --- | --- | --- |
| Maximin | Negative sum | First front with Maximin truncation, then scalar fill |
| NSGA-II | Rank and crowding | Complete layers, crowding on the split layer |
| Hybrid | Rank and crowding | First front with Maximin truncation, then scalar fill |
| Ranked hybrid | Rank and crowding | Complete layers, Maximin on the split layer |

Maximin starts at minimum f1 and repeatedly chooses the point with
the greatest distance to the closest retained point, after dividing
each objective by its front range. The opposite endpoint comes second
on a nonconstant front. Rank and crowding refer to the full union at
selection time. Scalar fill can retain deeper-layer parents, so the
hybrid computes crowding on those layers too. The two hybrids apply
the same survival rule when the first front exceeds capacity.

## Evidence and reproduction

Build the [benchmark worker](../benchmarks/README.md). From the repository
root, choose a fresh output directory and keep the original worker
for the separate serial measurements.

```sh
worker=build/bench/benchmarks/gaul_benchmark
python3 -B benchmarks/multi/hybrid.py "$worker" build/zdt-hybrid --jobs 7
python3 -B benchmarks/multi/hybrid_report.py build/zdt-hybrid --time-worker "$worker"
```

[Compact results](benchmark/0.1853/zdt-hybrid/) include pilot.json
(grid, seed hash, compiler and worker metadata), pilot.csv (trial costs
and counts), checkpoints.csv (both sets), serial.csv (timing replay),
cells.csv (medians), effects.csv (paired differences) and SHA256SUMS.
To reproduce the last two tables, run hybrid_report.py on a writable
copy without --time-worker. The primary metric is IGD, lower is better.
HV, GD, Spread, duplicates and segment coverage are secondary. The
effects table orients each difference to favor the alternative when
positive. Resample ten matched seeds with replacement 10000 times
using seed 185301 and report nearest-rank 2.5% and 97.5% percentiles
of the paired median gain. These intervals are descriptive. The same
seeds contribute to multiple comparisons.

All 240 trials reached 100000 evaluations. Initial genome hashes matched
by seed. Each hybrid and size reproduced front.csv and summary.csv
byte for byte on a second ZDT1 run with seed 185600. The four original
bounded policies reproduced the 6.5.1 worker events on ZDT3 seed 185200
after excluding memory and the newly added operator counters.

On Windows the four hybrid configurations gave identical objective
streams across MinGW-w64 and MSVC x86/x64 for ZDT1 and ZDT2 at 10000
calls on seed 185600. ZDT3 f1 matched at every call. The largest
absolute f2 difference versus MinGW-w64 was 8.89e-16 or less.
All reported comparisons use a single GCC 15.2 Release build on WSL.

## Quality at 10000 evaluations

Median archive IGD. The last column counts archives covering all five
ZDT3 segments within the fixed 0.01 radius.

| Family | Batch | ZDT1 | ZDT2 | ZDT3 | All five |
| --- | ---: | ---: | ---: | ---: | ---: |
| Maximin | 100 | 0.003822 | 0.48862 | 0.084612 | 1/10 |
| NSGA-II | 100 | 0.004978 | 0.005413 | 0.011472 | 10/10 |
| Hybrid | 100 | 0.005628 | 0.003764 | 0.012705 | 10/10 |
| Ranked hybrid | 100 | 0.005631 | 0.005919 | 0.012436 | 10/10 |
| Maximin | 180 | 0.005546 | 0.48874 | 0.12773 | 0/10 |
| NSGA-II | 180 | 0.006877 | 0.007437 | 0.014423 | 10/10 |
| Hybrid | 180 | 0.007099 | 0.008663 | 0.017964 | 10/10 |
| Ranked hybrid | 180 | 0.007567 | 0.008133 | 0.014049 | 10/10 |

With 100 offspring the scalar-fill hybrid beats NSGA-II on ZDT2
archive IGD in eight pairs. With 180, the median hides four poor
ZDT2 results at seeds 185602, 185606, 185607 and 185608. Their IGD
ranges from 0.174 to 0.610. The last archive has just three unique
points. All four recover to IGD below 0.00009 by 100000 calls.

## Quality at 100000 evaluations

Median IGD for archive / survivors.

| Family | Batch | ZDT1 | ZDT2 | ZDT3 |
| --- | ---: | ---: | ---: | ---: |
| Maximin | 100 | 0.000096 / 0.004393 | 0.000019 / 0.003882 | 0.000156 / 0.004579 |
| NSGA-II | 100 | 0.000109 / 0.004857 | 0.000137 / 0.004730 | 0.000113 / 0.005384 |
| Hybrid | 100 | 0.000080 / 0.004467 | 0.000069 / 0.003901 | 0.000130 / 0.004579 |
| Ranked hybrid | 100 | 0.000075 / 0.004470 | 0.000081 / 0.003892 | 0.000135 / 0.004589 |
| Maximin | 180 | 0.000114 / 0.004417 | 0.000021 / 0.003883 | 0.000170 / 0.004593 |
| NSGA-II | 180 | 0.000129 / 0.005150 | 0.000144 / 0.005360 | 0.000146 / 0.005408 |
| Hybrid | 180 | 0.000086 / 0.004466 | 0.000083 / 0.003893 | 0.000157 / 0.004588 |
| Ranked hybrid | 180 | 0.000080 / 0.004466 | 0.000090 / 0.003900 | 0.000138 / 0.004583 |

Each hybrid returned 100 distinct nondominated survivors in every
long trial. Each beat NSGA-II on survivor IGD in 60/60 matched cases
across both batches. Against Maximin the corresponding win counts
are only 23/60 for Hybrid and 12/60 for Ranked hybrid. On ZDT1 and
ZDT2, median survivor Spread is near 0.306 for both hybrids and
0.382–0.444 for NSGA-II. All modes cover all five ZDT3 segments.

Smaller batches win 28/30 and 26/30 archive IGD pairs for Hybrid and
Ranked hybrid respectively at 10000 calls. At 100000 these counts
fall to 25/30 and 18/30. For survivor IGD at the long budget the
counts are 14/30 and 13/30. Updating more frequently helps early
archive coverage without guaranteeing better final survivors.

For Hybrid versus NSGA-II with 100 offspring, the paired median gain
in archive IGD is 0.000022 on ZDT1 (95% interval 0.000012 to 0.000036)
and 0.000064 on ZDT2 (0.000051 to 0.000087). ZDT3 is less conclusive
at -0.000020 (-0.000023 to 0.000009). For the final population the
three gains are 0.000390, 0.000845 and 0.000794, with all three
intervals above zero.

## Serial worker costs

A separate 240-run replay rotates the eight modes by seed within each
task. Median elapsed seconds per 100000 calls include startup and
writing events to a temporary file. The Python collector is excluded.
Peak MiB is the median across 30 trials per configuration. Smaller
batches emit more generation snapshots. Timings describe this worker
and host, including output overhead.

| Family | Batch | ZDT1 | ZDT2 | ZDT3 | Peak MiB |
| --- | ---: | ---: | ---: | ---: | ---: |
| Maximin | 100 | 0.5596 | 0.5303 | 0.5535 | 2.98 |
| NSGA-II | 100 | 0.4309 | 0.4150 | 0.4270 | 2.96 |
| Hybrid | 100 | 0.5505 | 0.5449 | 0.5443 | 2.97 |
| Ranked hybrid | 100 | 0.5639 | 0.5477 | 0.5512 | 2.97 |
| Maximin | 180 | 0.4615 | 0.4407 | 0.4461 | 3.00 |
| NSGA-II | 180 | 0.3717 | 0.3564 | 0.3681 | 2.99 |
| Hybrid | 180 | 0.4488 | 0.4443 | 0.4600 | 2.99 |
| Ranked hybrid | 180 | 0.4551 | 0.4437 | 0.4532 | 2.99 |

## Recommendation

Use Hybrid with 100 offspring as a candidate when both early coverage
and the diversity of the returned population matter. Its median worker
time is about 27–31% higher than NSGA-II with the same batch. NSGA-II
remains attractive when time is tight, especially for the ZDT3 archive.
Maximin alone remains competitive for terminal survivor IGD, but can
lose large parts of ZDT2 and ZDT3 early. Prefer the ranked hybrid over
scalar fill if 180 offspring are required and early ZDT2 coverage matters.
Keep these as experimental policies. A comparison at matched elapsed
time on new seeds would test whether the gains survive the worker cost.
