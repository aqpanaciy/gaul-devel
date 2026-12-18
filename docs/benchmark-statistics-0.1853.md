# Benchmark Suite statistics and offline reporting

Step 6.6 applies the [v1 protocol](benchmark-suite.md) to the current
sequential adapters. The [compact input](benchmark/0.1853/statistics/input/)
contains the plan, environment, configurations and final observations.
The [generated report](benchmark/0.1853/statistics/output/report.md)
and [tables](benchmark/0.1853/statistics/output/) can be regenerated
without a compiler, GAUL library, worker executable or network.

## Reproduction

From a checkout with the same matrix and ZDT reference inventories,
choose a new destination. The report reads the two verified input files
and does not invoke any benchmark.

```sh
base=docs/benchmark/0.1853/statistics
python3 -B benchmarks/report.py "$base/input" build/replay
diff -ru "$base/output" build/replay
```

To repeat the experiment, build the [worker](../benchmarks/README.md)
and choose an available logical CPU. Use fresh directories. The full
pilot can take several minutes and writes hundreds of MB of raw data.

```sh
taskset -c 2 python3 -B benchmarks/series.py build/bench/benchmarks/gaul_benchmark build/pilot --profile pilot
python3 -B benchmarks/compact.py build/pilot build/input
python3 -B benchmarks/report.py build/input build/results
```

The runner writes plan.json with the matrix and seed hashes before the
first process. For each seed it shuffles the configurations using a
separate Python random stream seeded once with 185301. Each invocation
creates its own gaul-trial-v1 directory. elapsed.csv records the CLI
wall time, including process startup and offline front analysis. Worker
seconds cover the worker process and its event output. No warm-ups or
repeats enter this pilot. Times are local capacity estimates on a shared
host. Use a dedicated machine for performance decisions.

| Profile | Sizes | Seeds | Budget | Configurations | Trials |
| --- | --- | --- | ---: | ---: | ---: |
| smoke | minimum | 185300 | 1000 | 25 | 25 |
| pilot | all | 185200 to 185209 | 100000 | 73 | 730 |
| regression | extremes | 185310 to 185319 | 100000 | 41 | 410 |
| research | all | 185400 to 185499 | 100000 | 73 | 7300 |

The expansion uses 16 binary GA cells, 48 real GA, DE and PSO cells
and nine ZDT cells at full size coverage. The v1 matrix supplies
dimensions and profile seeds. This study explicitly adds Classic PSO
to the real methods and NSGA-II to both native ZDT survival policies.
DE uses corrected rand/1/bin-v2 with F = 0.8 and CR = 0.9. All runs
use the built-in generator, population 100, a fixed budget and replicate
zero. An objective vector costs one call. The planned regression and
research seeds have appeared in earlier studies. Reserve a fresh block
before independent confirmation of any finding.

## Evidence contract

- compact.py requires the complete scheduled grid, one trial per key
  and a matching CLI exit status. It verifies the raw file inventory,
  configuration and seed hashes, objective and reference versions,
  environment and build consistency, checkpoint sequence, initial
  population, terminal state and scalar first hits. It takes final ZDT
  indicators from the checksummed trial summaries and verifies the
  front schema and reference hashes. It does not recompute the front
  distances. Keep each raw trial for that purpose.
- The compact gaul-series-v1 manifest maps configuration IDs to full
  settings. runs.csv retains trial inventory hashes, counts, objectives,
  first hits, failure reasons, elapsed times, diversity, population
  hashes and final front metrics. Missing or extra trials, duplicate
  keys, version mismatches, over-budget outcomes, invalid scores or
  inconsistent first hits invalidate the series. Resource stops and
  recorded worker failures remain visible. Only completed trials count
  towards quality estimates. Do not mix timed trials or early stopping
  with fixed-budget evidence.
- summary.csv contains Wilson 95% intervals and first-hit distributions
  for the binary optimum and all three real targets. ERT sums first hits
  and actual costs of valid misses, divided by successes. Empty cells
  mean unavailable. A valid series with no successes has rate zero
  and undefined ERT. A series without valid runs has no rate. Front
  quality has no scalar success target.
- distributions.csv gives the observation count, median, arithmetic
  mean, sample SD (at least two observations), minimum and maximum
  per metric. Diversity uses normalized Hamming distance or RMS distance
  scaled by coordinate ranges. ZDT archive and survivor metrics remain
  separate. Spread is per segment on ZDT3 and omits undefined values.
  Only elapsed_all includes failures. costs.csv scales each observed
  cell's mean CLI time by its planned seed count. Minima and maxima give
  scenarios, without an assumption about a runtime distribution.
- effects.csv compares methods within each task and size, pairing
  successful executions by seed and identical initial population
  digest. First-hit comparisons use the strict target and require
  hits by both methods. Check success rates and ERT for censoring.
  The paired gain is baseline minus alternative for costs, error and
  IGD, with the sign reversed for HV. Draw 10000 bootstrap samples of
  whole pairs with replacement (seed 185301). Use ordered median
  differences at one-based ranks 250 and 9750. A single pair gives
  no interval. The screen does not adjust for multiple comparisons.

## Practical thresholds before control runs

Require the entire interval to clear the threshold in one direction.
For worker seconds and strict first-hit calls use 10% of the paired
baseline median. For final error use the larger of 10% of that median
and one score unit on binary tasks or 1e-6 on real tasks. Use an
absolute 0.0001 for HV and IGD on these ZDT references. These choices
flag candidates for replication. They do not gate CI or establish
universal tolerances. Treat any unexpected resource failure as a
separate reliability issue. Missing data, incompatible versions and
accounting violations fail validation immediately.

## Pilot findings

The worker came from f75a886 on WSL2, GCC 15.2 Release, Xeon X5675,
logical CPU 2. Windows builds shared the host for part of the pilot.
The series made 71634014 vector or scalar calls. Of 730 trials, 700
used the full 100000 calls. The remaining 30 were all native
`pareto_set` trials. They reached the live-population limit after
40932 to 64419 calls and consumed 158.58 seconds of CLI time. Their
partial fronts cannot supply 100000-call controls. Preserve them as
resource diagnostics and evaluate bounded strategies for matched work.

| Series | Trials | CLI seconds | Range from cell extremes |
| --- | ---: | ---: | ---: |
| Pilot, observed | 730 | 516.0 | — |
| Regression, projected | 410 | 420.0 | 372.2 to 523.8 |
| Research, projected | 7300 | 5160.3 | 4598.2 to 6739.9 |

The projections include the current resource stops. Re-estimate after
changing a limit or survival policy. Worker time was 249.47 seconds.
The additional one-time pilot compaction and report generation took
42.2 and 4.6 seconds respectively. The projections exclude both, build
time and packaging. Smoke, regression and research are separate profiles.
No full regression or research run was needed for these estimates.

### Interpretation

- Binary GA reached the optimum in 68 of 160 trials. Trap-5 at 30 bits
  illustrates why hit times alone can mislead. The two successes took
  1570 and 2206 calls. The success rate was 20% (Wilson 95% interval
  5.67% to 50.98%). Eight misses raise ERT to 401888 calls, beyond a
  single trial's cap. Larger Trap-5 instances had no successes.
- On the 160 real trials per method, GA, DE and PSO hit 1e-6 in 89,
  90 and 107 trials. These are counts across different tasks and sizes,
  without a single pooled confidence interval. On Sphere 20D both GA
  and PSO succeeded ten times. GA hit the target a paired median 4448
  calls earlier (95% interval 2955 to 5173). DE recorded no hit.
- No method hit 1e-6 on Rastrigin 20D. Median errors were 2.986 for GA,
  148.054 for DE and 22.884 for PSO. Sample SDs were 1.159, 11.651 and
  10.892. The paired median error advantage of GA over PSO was 19.477
  (95% interval 14.726 to 25.869). This warrants an independent check.
- On ZDT3, NSGA-II reduced survivor IGD relative to `best_set` by a
  paired median 0.463524 (95% interval 0.460981 to 0.580713).
  Median survivor coverage increased from two segments to five.
  Archive IGD improved by 0.135777 (0.100978 to 0.157747).
  These comparisons involve only the two completing policies.

### Verification

The required CTest case `benchmark_statistics` covers hand-computed
0%, partial and 100% success, empty valid sets, resource exclusions,
paired direction and matching, duplicate and incomplete designs,
tampered files and incompatible versions. It also executes the smoke
profile and compares two replays with worker invocation disabled.
On Windows, regenerating all seven pilot output files from the WSL
compact input reproduced every byte. The full separate archive
`statistics-pilot.tar.gz` includes the 730 raw trials, plan, elapsed
times and both compact directories. Its SHA-256 is
`6aa80096a51e83d2af0adcf4f384b6a1609e6ea5ceff8519dca1e7c1c408068a`.
