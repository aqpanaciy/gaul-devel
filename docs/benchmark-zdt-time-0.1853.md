# Equal-time ZDT evolution and Maximin cost

Step 6.5.3 compares the [four strategies from 6.5.2](benchmark-zdt-hybrid-0.1853.md)
with 100 survivors and 100 children (45 crossover pairs and ten mutants).
Maximin uses scalar parent tournaments. Hybrid uses crowded tournaments
and scalar fill after the first front. Ranked hybrid uses crowded
tournaments and successive layers, truncating the split layer by Maximin.
NSGA-II uses crowding on that layer. The earlier evaluation-budget
series and public GAUL API are unchanged.

## Exact two-objective optimization

The reference loop stores the nearest selected distance for each
unselected point. Every pick scans the front again. On a sorted
nondominated two-objective front x is nondecreasing and y is
nonincreasing. Within a gap between selected points, moving to a
more distant selected index on either side cannot decrease either
absolute coordinate difference. Consequently only the two bordering
selected points can determine the nearest distance. On the outer gap
only the left boundary exists.

The experimental implementation stores each nonempty gap's best
candidate in a max-heap. Start with the leftmost point, take the
global best gap, split it at the winning candidate and rescan only
the two children. Both implementations divide by the same two ranges
before squaring. Equal distances favor the earliest index, including
duplicate coordinates and constant layers. For n candidates and k
picks, balanced splits take O(n log k + k log k) work. Skewed splits
can still take O(nk). Storage is linear. The argument relies on two
objectives and does not extend directly to arbitrary dimensions.

## Protocol

- GCC 15.2 Release on Linux under WSL. Pin serial measurements to
  logical CPU 2 (Xeon X5675 host). Use the built-in generator with
  fresh seeds 185610–185619 and one warm-up per configuration on ZDT1
  with seed 185199. For each task, seed and repeat shuffle the seven
  cases using a separate Python stream seeded with 185302.
- Compare NSGA-II and each of the three Maximin policies with either
  the original scan or the interval heap. Three repeats per seed give
  630 timed trials. The selected batch size aligns the 100000-call
  measurement with a complete generation.
- Start a monotonic wall clock before population creation, after RNG
  seeding and trace allocation. Include initialization, GAUL evolution,
  scoring, ranking, truncation, in-memory trace writes and periodic
  memory checks. Exclude process startup, final cleanup, output and
  offline quality analysis. The nested selection timer covers the
  bounded selector including rank and crowding work. It excludes
  GAUL sorting, copying the pool and deleting rejected entities.
- Record time at every completed generation. At 20 and 150 ms use
  exactly the last completed generation at or before the deadline.
  Record the next time as an upper bracket. Continue to the later of
  100000 calls and the first boundary past 150 ms. Extra work never
  enters the earlier quality estimates. Reject unbracketed trials or
  a binding 500000-call safety cap.
- Verify identical initial objective vectors within each task and
  seed. For each method compare every evaluated pair and ordered
  survivor pair byte for byte across implementations and repeats
  through their common prefix. Keep the longest trace. The SHA-256
  digest at 100000 calls is an additional fixed-work check.
- For each task, seed, method and time budget take the median of
  three completed call counts. Compute both fronts at that observed
  count using the frozen [ZDT protocol](benchmark-suite.md).
  Take medians over ten seeds. Use paired median gains with 10000
  bootstrap resamples of the seed pairs (seed 185301, nearest-rank
  2.5% and 97.5% endpoints). Positive values favor the alternative.
  The two time limits share trajectories. Treat intervals as
  exploratory and keep the seed as the unit of replication.
- For speedups, first take the median time per seed, then the median
  paired scan/heap ratio. The full fixed-cost timings answer a
  different question from quality at a wall-time deadline.

## Reproduction

Build [gaul_benchmark](../benchmarks/README.md) with Release flags.
Choose an available CPU, avoid concurrent workloads during the timed
stage and use a new directory. The other stages can run in parallel
across seeds after all timings have finished.

```sh
worker=build/bench/benchmarks/gaul_benchmark
taskset -c 2 python3 -B benchmarks/multi/timed.py "$worker" build/zdt-time
python3 -B benchmarks/multi/time_quality.py build/zdt-time --jobs 7
python3 -B benchmarks/multi/time_report.py build/zdt-time
```

[Compact evidence](benchmark/0.1853/zdt-time/) includes manifest.json
(build, hashes, affinity and schedule), timing.csv (all repeats),
quality.csv (both sets at both deadlines), costs.csv (fixed work),
cells.csv (median quality), effects.csv (paired comparisons) and
SHA256SUMS. Run time_report.py on a writable copy to regenerate
the last three tables. Raw traces are private native-endian binary64
blocks of 400 doubles per batch, first the 100 new objective pairs
then the 100 surviving pairs. The separate archive contains these
traces and the compressed front tables. Memory includes the traces
and depends on the number of completed batches.

## Fixed work and throughput

All 630 trials bracketed both deadlines. The median time remaining at
the last accepted generation was 0.104 ms at 20 ms and 0.106 ms at
150 ms, with maxima below 0.47 and 0.32 ms respectively. Peak worker
memory including traces stayed below 6.24 MiB. All common prefixes
matched. The preliminary ZDT1 series was set aside after correcting
an initialization check that compared different tasks' objective
values. All published measurements come from one fresh complete run.

Median milliseconds for 100000 calls, with the original scan followed
by the interval heap. The last two columns give paired speedups.

| Task | Policy | Selection ms | Evolution ms | Selection speedup | Evolution speedup |
| --- | --- | ---: | ---: | ---: | ---: |
| ZDT1 | Maximin | 156.19 → 49.02 | 283.43 → 176.40 | 3.18× | 1.61× |
| ZDT1 | Hybrid | 147.35 → 47.82 | 275.22 → 175.56 | 3.09× | 1.58× |
| ZDT1 | Ranked hybrid | 147.22 → 47.42 | 274.65 → 173.57 | 3.10× | 1.57× |
| ZDT2 | Maximin | 144.30 → 47.05 | 269.88 → 172.03 | 3.07× | 1.57× |
| ZDT2 | Hybrid | 149.49 → 48.52 | 275.05 → 173.47 | 3.08× | 1.59× |
| ZDT2 | Ranked hybrid | 148.59 → 47.84 | 274.18 → 172.41 | 3.10× | 1.59× |
| ZDT3 | Maximin | 147.35 → 53.01 | 276.91 → 181.64 | 2.77× | 1.52× |
| ZDT3 | Hybrid | 140.94 → 51.81 | 269.24 → 179.14 | 2.72× | 1.50× |
| ZDT3 | Ranked hybrid | 141.58 → 52.03 | 270.39 → 180.14 | 2.72× | 1.50× |

NSGA-II takes 156.01, 153.63 and 156.95 ms respectively. It retains
a throughput advantage on all three tasks. At 150 ms it completes a
median 95500–97550 calls across tasks. The optimized Maximin policies
complete 82650–87250, compared with 54350–57600 for the original scan.
These measurements exclude the per-event formatting and file writes
included in 6.5.2, so the absolute times belong to separate series.

## Quality at the deadlines

Median IGD (lower is better). Each cell gives evaluated archive /
surviving population. NSGA-II uses crowding alone. The three other
policies below use the optimized Maximin implementation. Both versions
are reported in cells.csv, including HV, GD, duplicates and per-segment
Spread for ZDT3.

| Time | Policy | ZDT1 | ZDT2 | ZDT3 |
| --- | --- | ---: | ---: | ---: |
| 20 ms | NSGA-II | 0.003649 / 0.006505 | 0.003549 / 0.006122 | 0.006857 / 0.008617 |
| 20 ms | Maximin | 0.003120 / 0.005493 | 0.392197 / 0.392239 | 0.067869 / 0.068035 |
| 20 ms | Hybrid | 0.004166 / 0.006289 | 0.003471 / 0.005747 | 0.007663 / 0.009147 |
| 20 ms | Ranked hybrid | 0.004287 / 0.006405 | 0.003887 / 0.005953 | 0.007265 / 0.008719 |
| 150 ms | NSGA-II | 0.000123 / 0.005050 | 0.000142 / 0.004788 | 0.000135 / 0.005437 |
| 150 ms | Maximin | 0.000136 / 0.004387 | 0.000027 / 0.003882 | 0.000195 / 0.004585 |
| 150 ms | Hybrid | 0.000116 / 0.004464 | 0.000106 / 0.003887 | 0.000187 / 0.004581 |
| 150 ms | Ranked hybrid | 0.000112 / 0.004472 | 0.000115 / 0.003907 | 0.000183 / 0.004586 |

At 20 ms NSGA-II and both hybrids cover all five ZDT3 segments in
10/10 trials each. Maximin covers them in 1/10. At 150 ms all seven
cases cover them in every trial. Median survivor Spread for Hybrid
is 0.306 on ZDT1 and ZDT2 versus 0.393 and 0.381 for NSGA-II.

At 150 ms the optimized Hybrid wins on survivor IGD against NSGA-II
in 28/30 pairs. The median paired gains and 95% intervals are
0.000580 [0.000245, 0.000735] on ZDT1, 0.000852 [0.000694, 0.001014]
on ZDT2 and 0.000850 [0.000843, 0.000983] on ZDT3. The ranked hybrid
also wins 28/30. For archive IGD the Hybrid wins 8/10, 10/10 and 0/10
respectively. The ZDT1 interval includes zero. On ZDT3 the median
archive change favors NSGA-II by 0.000050 [0.000036, 0.000061].

The heap is faster for both selection and full evolution in all 90
paired fixed-work comparisons. Its extra evaluations improve archive
IGD in 90/90 comparisons at 150 ms relative to the original scan.
The final population can move away from a previously good distribution.
For example, optimized Hybrid improves ZDT1 survivor IGD over the scan
in only 1/10 pairs at this deadline, despite identical common prefixes.

## Decision

Use the interval heap for future two-objective Maximin experiments,
keeping the scan as an oracle. Leave the existing evaluation-budget
worker and library defaults intact. Prefer NSGA-II for rapid archive
coverage on ZDT3. Prefer an optimized hybrid for diverse survivors at
150 ms when early ZDT3 coverage also matters. Maximin alone performs
well at 150 ms on ZDT2 but is unreliable at 20 ms. These timings apply
to the tested CPU, workload and population size. More expensive
objective functions would reduce the fraction of time spent selecting
survivors.
