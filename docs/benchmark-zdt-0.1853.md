# ZDT pilot for GAUL 0.1853

Step 6.5 exercises both GAUL multiobjective survival policies. This is
a pilot on ten seeds per cell, with no release thresholds. The library
and public API are unchanged.

## Protocol and evidence

Use the [suite definitions](benchmark-suite.md#two-objective-minimization)
and [frozen inputs](benchmark/0.1853/zdt/). The three gzip files contain
ASCII CSV without a header. SHA256SUMS covers the **uncompressed** bytes.
The fronts contain 100001, 100001 and 26574 points. ZDT3 retains inclusive
index ranges 0–8300, 18223–25776, 40932–45388, 61840–65251 and
82334–85183. Keep the shipped files for replication. To audit generation
in a fresh directory, run the following from the source root.

```sh
python3 -B benchmarks/multi/indicators.py build/reference-audit
diff docs/benchmark/0.1853/zdt/SHA256SUMS build/reference-audit/SHA256SUMS
python3 -B benchmarks/multi/pilot.py build/bench/benchmarks/gaul_benchmark \
  build/zdt-pilot --jobs 6
```

See the [build instructions](../benchmarks/README.md). The pilot ran on
GCC 15.2 Release, Linux under WSL, with six independent single-threaded
workers at a time. Seeds 185200–185209, ZDT1–3, two survival policies
and two separate budgets give 120 trials. The 10000-call budget was
added after a smoke run reached the live cap. We verified identical
initial genome hashes for each seed and matching prefix metrics across
budgets. The short trials supply the matched comparison. Long trials
that stopped early supply resource diagnostics only. Timings include
worker startup and event output, exclude Python analysis and are
unsuitable for speed comparisons under concurrent load.

- [pilot.json](benchmark/0.1853/zdt/pilot.json) records the grid, build,
  source base with local changes, binary and script hashes.
- [pilot.csv](benchmark/0.1853/zdt/pilot.csv) records costs, status,
  population and front sizes. [checkpoints.csv](benchmark/0.1853/zdt/checkpoints.csv)
  contains both fronts' metrics. Join on configuration, instance, seed
  and replicate. PILOT-SHA256SUMS covers these three files.
- Each fresh trial writes front.csv, trace.csv and the remaining
  [interchange files](benchmark-suite.md#data-interchange). Member IDs
  are zero-based indices in increasing f1 within each set and checkpoint.
  All reference hashes refer to v1. Keep empty fields for missing metrics.

Each genome has 30 doubles in [0,1]. Start with 100 individuals. Use the
built-in stream, best-of-two selection, blend crossover (alpha 0.5,
ratio 0.9), single-axis Gaussian mutation (sigma 0.1, ratio 0.1)
and clipping. Maximize the negative sum for ranking and negate each
cost for GAUL's fitness vector. Count one call for the objective pair.
The archive includes every evaluation, including partial generations.
Discarding dominated points between updates is safe by transitivity.
Survivors refer to the last completed generation at or before each
checkpoint. Before initialization completes this set is empty.
The trace records survivor growth at every completed generation.

The indicator implementation sorts by f1 then f2 and keeps strict f2
minima with exact multiplicities. Nearest-neighbor indices between two
such fronts are monotone, so recursive interval restriction avoids a
full distance matrix. Tests compare against exhaustive search, small
hand calculations and exact references. ZDT3 reports five separate
Spread fields. Segment coverage uses the 0.01 Euclidean radius.

## Equal cost at 10000 evaluations

Medians across ten valid trials per row. Quality uses the evaluated
archive. The last two columns describe the surviving population.

| Task | Survival | HV ↑ | GD ↓ | IGD ↓ | Unique archive | Population | Unique survivors |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| ZDT1 | Best | 0.756451 | 0.013679 | 0.073247 | 230 | 100 | 68.5 |
| ZDT1 | Pareto | 0.849202 | 0.005892 | 0.018219 | 391.5 | 375 | 371 |
| ZDT2 | Best | 0.131746 | 0.002290 | 0.471771 | 4 | 100 | 3 |
| ZDT2 | Pareto | 0.131746 | 0.002474 | 0.471771 | 4 | 100 | 4 |
| ZDT3 | Best | 0.651749 | 0.341055 | 0.452379 | 66.5 | 100 | 13.5 |
| ZDT3 | Pareto | 0.984442 | 0.008557 | 0.200968 | 286 | 267.5 | 265 |

Pareto produced larger HV and smaller IGD in all ten pairs for both
ZDT1 and ZDT3. ZDT1 median Spread dropped from 1.414 to 0.843.
On ZDT2 nine pairs tied on both HV and IGD. Low GD accompanies
poor coverage here. On ZDT3 Best covered one segment nine times and
two once. Pareto covered one, two or three segments in four, five and
one trials respectively. Neither mode reached all five.

## Growth and the 100000-call ceiling

Best completed 30/30 long trials, with 100 survivors and peak live
count 290. Median archive HV reached 0.861140, 0.472915 and 1.128724.
On ZDT3 only three distinct nondominated survivors remained at the
median, with a median duplicate fraction of 0.97. The median archive
had 52900.5 unique points. Keeping separate sets matters.

Pareto stopped on the 10000-live-individual limit in **30/30** long
trials. The limit includes parents and offspring awaiting evaluation.
The selector refuses an allocation that would cross the cap, including
a pair at size 9999. The incomplete batch contributes no survivor update.
The table reports per-task medians except for the call ranges.

| Task | Calls at stop (range) | Median calls | Last population | Unique survivors | Peak MiB Best / Pareto |
| --- | ---: | ---: | ---: | ---: | ---: |
| ZDT1 | 50666–60778 | 55028.5 | 3675 | 3651.5 | 2.93 / 7.16 |
| ZDT2 | 40932–57819 | 52376 | 3592 | 3571 | 2.97 / 7.13 |
| ZDT3 | 51818–64419 | 57070.5 | 3678.5 | 3660 | 2.98 / 7.23 |

Worker memory excludes the Python collector. Linux VmHWM avoids
including the launcher's pre-exec peak in ru_maxrss. A one-call
control with a 70 MB parent allocation reported 82403328 bytes via
ru_maxrss and 2899968 bytes via VmHWM. Repeating the entire pilot
after changing accounting reproduced checkpoints.csv byte for byte.
No trial approached the 1 GiB limit.

Keep both policies and label resource stops explicitly in regression
reports. Use the short series for matched pilot comparisons. A bounded
survival strategy with diversity preservation would need its own
configuration and independent validation before claiming performance
at 100000 evaluations.
