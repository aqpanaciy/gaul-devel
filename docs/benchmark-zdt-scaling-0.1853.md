# Population scaling and two-objective Maximin

Step 6.5.4 extends the [equal-time study](benchmark-zdt-time-0.1853.md)
with fixed-work timings and two quality checkpoints. The four policies
and the exact interval heap remain private to the benchmarks.

## Design

- Compare NSGA-II, Maximin, Hybrid and Ranked hybrid on ZDT1, ZDT2
  and ZDT3 in 30 dimensions. NSGA-II uses crowding to truncate the
  split layer. Maximin and Hybrid keep the first front and fill any
  remaining slots in scalar order. Maximin uses scalar parent
  tournaments. Both hybrids and NSGA-II use crowded tournaments.
  Ranked hybrid fills successive layers and truncates the split layer
  by Maximin. Run all three Maximin policies with both the reference
  scan and the heap. The suffix `_100` identifies the original
  one-to-one profile. The size column supplies the actual population.
- Initialize N individuals and generate N offspring per generation.
  With 100000 evaluations this gives 999, 399, 199 and 99 generations
  at N = 100, 250, 500 and 1000. Also compare after 99 generations
  (100N evaluations including initialization). The two checkpoints
  coincide for N = 1000 and are stored once.
- Mutate 10% of offspring and generate the rest in crossover pairs.
  At N = 250 alternate 24 and 26 mutants, starting with 24 on even
  seeds and 26 on odd seeds. The final count is 9974 or 9976 out
  of 99750, exactly 10% across the six seeds. Check every batch.
- Use the built-in RNG with fresh seeds 185620 through 185625.
  Check the common prefix of initial objective pairs across sizes.
  For each task and seed shuffle sizes and then cases within each size
  using a separate stream seeded with 185303. Warm up each of the
  seven cases on ZDT3 at N = 100 with seed 185199 and 10000 calls.
- On ZDT3 also apply 256 dependent sine evaluations per objective
  vector, starting at x[0] and writing the result to a volatile sink.
  This models extra serial arithmetic while preserving both objectives.
  Compare SHA-256 of all evaluated and ordered survivor objective pairs
  and check first-front counts across costs and implementations.
  These checks cover objective traces, including duplicates. They do
  not distinguish different genotypes with identical objective pairs.
- Measure one serial run per configuration and seed on logical CPU 2
  of a Xeon X5675 host under WSL with GCC 15.2 Release. Use monotonic
  elapsed time from population creation through the last generation,
  including initialization, scoring, GAUL evolution, memory sampling
  and in-memory recording. Exclude RNG seeding, trace allocation,
  cleanup, file output and offline analysis. Selection covers ranking,
  crowding and truncation inside the selector. GAUL sorting, copying
  candidates and deleting entities contribute to overall time only.
  Peak RSS includes the trace. The first-front count includes duplicates
  before truncation. Overflow is the fraction of generations after
  initialization with more than N points in that front. Ranked hybrid
  can also truncate a later layer.
- Compute medians over six seeds. Speedups are medians of paired
  scan/heap elapsed-time ratios. Report both the nondominated archive
  of all evaluated points and the nondominated subset of survivors
  using the [frozen indicators](benchmark-suite.md). Spread medians
  omit undefined values and are separate per segment on ZDT3.
  Full coverage requires a point within 0.01 of each reference segment.
  Results are descriptive. A single host and six seeds limit precision.

## Controlled selector experiment

Time the complete Maximin selector on a permuted smooth front and
a front with five separated segments. Vary the first front from N/2
to 2N at a fixed pool of 2N. Separately keep 100 out of 2000 candidates
while varying the first front from 100 to 2000. All remaining points
are dominated. Check the first-front count, target count, every rank
and every keep flag after warm-up. Alternate execution order over eight
pairs per configuration, averaging 4000/pool calls per observation.
This separates the cost of choosing more survivors from that of
processing a longer front. No objective calls enter these measurements.

## Timing results

All 288 distinct objective trajectories passed the pairing checks.
Median peak RSS across cases increased from 6.26 to 6.92 MiB between
100 and 1000 survivors. The largest observation was 7.06 MiB.

Median full evolution time in milliseconds for 100000 calls on the
original functions. Each cell gives ZDT1 / ZDT2 / ZDT3. The last three
columns use the interval heap.

| N | NSGA-II | Maximin | Hybrid | Ranked hybrid |
| ---: | ---: | ---: | ---: | ---: |
| 100 | 155 / 154 / 158 | 175 / 172 / 182 | 173 / 174 / 182 | 174 / 175 / 180 |
| 250 | 203 / 203 / 205 | 226 / 221 / 235 | 222 / 224 / 231 | 222 / 221 / 230 |
| 500 | 280 / 281 / 282 | 298 / 292 / 315 | 299 / 308 / 305 | 297 / 298 / 304 |
| 1000 | 427 / 430 / 427 | 427 / 413 / 418 | 438 / 503 / 446 | 438 / 439 / 434 |

Paired full evolution speedup over the scan. The last column gives
ZDT3 with added cost in the order Maximin / Hybrid / Ranked hybrid.

| N | Maximin ZDT1/2/3 | Hybrid ZDT1/2/3 | Ranked hybrid ZDT1/2/3 | Costly ZDT3 |
| ---: | ---: | ---: | ---: | ---: |
| 100 | 1.61 / 1.57 / 1.52 | 1.58 / 1.58 / 1.48 | 1.58 / 1.58 / 1.51 | 1.11 / 1.11 / 1.10 |
| 250 | 2.20 / 2.12 / 2.12 | 2.14 / 2.14 / 1.95 | 2.15 / 2.16 / 1.96 | 1.29 / 1.24 / 1.24 |
| 500 | 2.52 / 2.18 / 2.36 | 2.37 / 2.31 / 2.09 | 2.37 / 2.39 / 2.04 | 1.44 / 1.34 / 1.33 |
| 1000 | 1.60 / 1.00 / 1.00 | 1.80 / 1.62 / 1.41 | 1.88 / 1.82 / 1.27 | 1.00 / 1.17 / 1.13 |

The synthetic work added a median 6.66 microseconds per evaluation
across the 168 matched ZDT3 pairs. At N = 500 Maximin selection
accelerated by 7.99x and 8.07x at the two costs. Its share of runtime
with the heap fell from 19.6% to 6.2%. Full-run speedup consequently
fell from 2.36x to 1.44x. The absolute cost of real objectives and
the fraction of time outside selection will determine any transfer.

The peak full-run speedup at N = 500 reflects how often truncation
runs. For Maximin on ZDT3 the median overflow fractions were 93.6%,
78.4%, 51.8% and 0%. At N = 1000 the largest first fronts over all
six seeds were just 65 on ZDT2 and 298 on ZDT3. Both implementations
therefore took the same scalar-fill path throughout those trials.
Hybrid still overflowed in a median 20.2% of generations on ZDT3.

### Front size and number of survivors

Median paired speedup of the complete selector. Each cell gives
smooth / gapped results for a pool of 2N.

| N | Front N + 1 | Front 2N |
| ---: | ---: | ---: |
| 100 | 1.77 / 1.86 | 2.90 / 2.78 |
| 250 | 2.82 / 3.00 | 5.21 / 5.49 |
| 500 | 5.06 / 5.05 | 9.81 / 9.78 |
| 1000 | 9.36 / 9.67 | 17.42 / 17.99 |

Even a single excess point triggers the full greedy selection of N
points. At 2000 candidates and only 100 slots, the smooth-front
speedup was 1.00x, 1.37x, 1.89x, 2.72x and 3.45x at 100, 250, 500,
1000 and 2000 front members. With the same 2000 front members and
1000 slots the median selector time fell from 10.61 to 0.61 ms.
Front length alone cannot predict the benefit.

## Quality results

Median IGD in ZDT1 / ZDT2 / ZDT3 order (lower is better). The last
column counts seeds with complete ZDT3 survivor coverage at 100000 calls.

| N | Policy | Survivors, 100000 calls | Survivors, 99 generations | Archive, 100000 calls | All five |
| ---: | --- | ---: | ---: | ---: | ---: |
| 100 | NSGA-II | 0.004837 / 0.004725 / 0.005268 | 0.007933 / 0.007900 / 0.013678 | 0.000122 / 0.000132 / 0.000131 | 6/6 |
| 100 | Maximin | 0.004416 / 0.003880 / 0.004584 | 0.006215 / 0.478671 / 0.063329 | 0.000106 / 0.000018 / 0.000149 | 6/6 |
| 100 | Hybrid | 0.004468 / 0.003888 / 0.004583 | 0.006992 / 0.005615 / 0.016617 | 0.000069 / 0.000076 / 0.000124 | 6/6 |
| 100 | Ranked hybrid | 0.004471 / 0.003919 / 0.004575 | 0.007396 / 0.007499 / 0.012792 | 0.000079 / 0.000088 / 0.000131 | 6/6 |
| 250 | NSGA-II | 0.001936 / 0.001940 / 0.002134 | 0.003291 / 0.003211 / 0.004858 | 0.000401 / 0.000351 / 0.000392 | 6/6 |
| 250 | Maximin | 0.001526 / 0.001517 / 0.001845 | 0.002818 / 0.455739 / 0.276734 | 0.000175 / 0.000023 / 0.000197 | 6/6 |
| 250 | Hybrid | 0.001551 / 0.001545 / 0.001893 | 0.002934 / 0.002482 / 0.004913 | 0.000231 / 0.000209 / 0.000354 | 6/6 |
| 250 | Ranked hybrid | 0.001548 / 0.001566 / 0.001882 | 0.002944 / 0.002999 / 0.004810 | 0.000212 / 0.000225 / 0.000331 | 6/6 |
| 500 | NSGA-II | 0.001123 / 0.001097 / 0.001239 | 0.001663 / 0.001666 / 0.002777 | 0.000438 / 0.000394 / 0.000550 | 6/6 |
| 500 | Maximin | 0.000790 / 0.004600 / 0.170267 | 0.023539 / 0.384863 / 0.298449 | 0.000209 / 0.004219 / 0.170196 | 0/6 |
| 500 | Hybrid | 0.000869 / 0.000872 / 0.001124 | 0.001517 / 0.001665 / 0.002435 | 0.000353 / 0.000345 / 0.000549 | 6/6 |
| 500 | Ranked hybrid | 0.000880 / 0.000877 / 0.001144 | 0.001558 / 0.001566 / 0.002656 | 0.000376 / 0.000339 / 0.000562 | 6/6 |
| 1000 | NSGA-II | 0.000868 / 0.000880 / 0.001828 | 0.000868 / 0.000880 / 0.001828 | 0.000677 / 0.000702 / 0.001818 | 6/6 |
| 1000 | Maximin | 0.036235 / 0.383788 / 0.278829 | 0.036235 / 0.383788 / 0.278829 | 0.036213 / 0.383788 / 0.278829 | 0/6 |
| 1000 | Hybrid | 0.000848 / 0.000937 / 0.001392 | 0.000848 / 0.000937 / 0.001392 | 0.000705 / 0.000813 / 0.001342 | 6/6 |
| 1000 | Ranked hybrid | 0.000852 / 0.000851 / 0.001658 | 0.000852 / 0.000851 / 0.001658 | 0.000705 / 0.000716 / 0.001640 | 6/6 |

At N = 500 each hybrid improved survivor IGD over NSGA-II on all
18 paired trials at 100000 evaluations. Hybrid also reduced median
Spread from 0.366 to 0.073 on ZDT1 and from 0.374 to 0.074 on ZDT2.
On ZDT3, Hybrid improved survivor GD from 0.000358 to 0.000344 and
HV from 1.329668 to 1.329734. The archive IGD advantage there was
small and inconsistent (3/6 wins). Maximin alone covered a median of
three segments and its survivor HV fell to 1.144716. At N = 250
Maximin had the best median survivor IGD on all three tasks at the
full budget, yet its ZDT2 and ZDT3 results after 99 generations show
a risk of poor early coverage.

## Decision

For diverse survivors at 100000 calls, use Hybrid with the heap at
N = 500 as a starting point for these tasks. It retained complete
ZDT3 coverage and cost about 8% more than NSGA-II there. Both hybrids
worked well at this size. Consider Ranked hybrid for ZDT2 at N = 1000.
At that size Hybrid lost all six ZDT2 IGD comparisons with NSGA-II.
For a low-cost archive, prioritize N = 100 with crowded tournaments.
Increasing N leaves fewer generations and often worsens archive IGD.
After 99 generations the larger populations also spent proportionally
more evaluations, so that comparison alone cannot establish efficiency.

Keep the reference scan for verification and use the exact heap when
truncating large two-objective fronts. Record the split-front size,
slots and overflow frequency in future studies. Avoid a switch based
only on population size. No library defaults or public APIs change.

## Reproduction

Build the [benchmark targets](../benchmarks/README.md) in Release mode.
Choose an available CPU and a fresh output directory. Complete both
timed stages before starting parallel analysis.

```sh
dir=build/zdt-scaling
taskset -c 2 python3 -B benchmarks/multi/scaling.py build/bench/benchmarks/gaul_benchmark "$dir"
taskset -c 2 build/bench/benchmarks/benchmark_front_cost > "$dir/front_cost.csv"
python3 -B benchmarks/multi/scale_quality.py "$dir" --jobs 7
python3 -B benchmarks/multi/scale_report.py "$dir"
```

[Compact evidence](benchmark/0.1853/zdt-scaling/) includes the schedule
and build metadata in manifest.json, 672 timing rows, 288 first-front
histories in growth.csv (including generation zero), 1008 quality rows,
656 paired selector measurements in front_cost.csv and SHA256SUMS.
Run scale_report.py on a writable copy to regenerate costs.csv,
cells.csv and fronts.csv. The separate archive contains one native-endian
binary64 trace per trajectory (N evaluated pairs then N survivor pairs per
batch), compressed front tables with multiplicities and RAW-SHA256SUMS.
