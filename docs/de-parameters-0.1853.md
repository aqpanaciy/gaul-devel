# DE weight and crossover study (6.4.2)

For Sphere, Rastrigin and Ackley, start with
**F=0.35 and CR=0.1** at 10D and 20D. On Rosenbrock the separate
follow-up favors **F=0.5 and CR=0.9** at 10D. No tested pair attained
the strict target on 20D Rosenbrock. Keep the existing defaults
F=0.8 and CR=0.9 to preserve the [6.4.1 controls](de-binomial-0.1853.md).

## Design

Use corrected rand/1/bin-v2 with fixed weight F on the difference vector.
CR controls the independent probability of taking each donor coordinate
after one forced coordinate. With D dimensions, the expected number of
selected coordinates is 1+(D-1)CR. Reducing CR from 0.9 to 0.1 changes
that expectation from 18.1 to 2.9 in 20D. Reducing F also shortens the
difference term. Neither setting changes the evaluation budget.

Use the built-in generator, 100 individuals, clipping and 100000 calls
including initialization. The first target hit never ends a trial.
Every comparison within a task, size and seed requires identical initial
coordinate hashes. Each process runs one sequential trial. Several
processes ran concurrently. Exclude wall time from comparisons.

| Stage | Seeds | Sizes | Cases | Trials |
| --- | --- | --- | --- | ---: |
| Grid | 185320 through 185329 | 10, 20 | Four tasks, sixteen pairs | 1280 |
| Independent check | 185330 through 185349 | 2, 5, 10, 20 | Four tasks, baseline and grid winner | 640 |
| Rosenbrock follow-up | 185350 through 185369 | 2, 5, 10, 20 | One task, three pairs | 240 |

The [design](benchmark/0.1853/de-sweep/design.json) uses seeds separate
from regression and Research. Select one pair by most hits at absolute
error 1e-6, then 1e-4, then 1e-2. Break further ties by lower total
cost, then lower F and CR. Cost charges the first strict hit for a
success and 100000 for a miss. It measures capped time to target in
calls. All 2160 trials actually consumed 216 million calls per pass.

## Grid

Strict hits out of 80 per pair. Rows vary the difference weight and
columns vary the crossover probability.

| F / CR | 0.1 | 0.3 | 0.6 | 0.9 |
| ---: | ---: | ---: | ---: | ---: |
| 0.35 | **60** | 50 | 41 | 43 |
| 0.50 | **60** | 50 | 40 | 50 |
| 0.65 | 50 | 50 | 30 | 30 |
| 0.80 | 40 | 40 | 20 | 10 |

At F=0.8, reducing CR alone from 0.9 to 0.1 gained 30 hits. At CR=0.9,
reducing F alone from 0.8 to 0.5 gained 40. Effects depend on the other
parameter and the task. The two leading pairs tied at all three targets.
At CR=0.1, F=0.35 won on capped cost (4438043 versus 4758571).
Both selected parameters are on the grid boundary. The study establishes
a winner among these settings only.

[Grid trials](benchmark/0.1853/de-sweep/grid-runs.csv),
[totals](benchmark/0.1853/de-sweep/grid-summary.csv) and
[per-instance results](benchmark/0.1853/de-sweep/grid-cells.csv).

## Independent check

| Dimension | Baseline strict hits | Selected strict hits | Baseline mean capped calls | Selected mean capped calls |
| ---: | ---: | ---: | ---: | ---: |
| 2 | 80/80 | 80/80 | 6844 | 8069 |
| 5 | 80/80 | 60/80 | 39966 | 34093 |
| 10 | 20/80 | 60/80 | 90396 | 44260 |
| 20 | 0/80 | 60/80 | 100000 | 66156 |

Across all sizes, strict hits increased from 180 to 260 out of 320.
There were 100 newly successful pairs and 20 losses, all on Rosenbrock
5D. Medium hits rose from 196 to 260 and loose hits from 216 to 267.
The capped cost fell by 35.7%. Clipped coordinates fell from 10045724
to 85444. Repair counts include repeated excursions and measure coordinates,
so a lower CR also gives fewer opportunities for repair.

For Sphere, Rastrigin and Ackley the selected pair succeeded on all 20
seeds at both 10D and 20D. Median first-hit calls in 20D were 29909.5,
75597 and 58800 respectively. On Rosenbrock, 10D median error increased
from 0.00726 to 0.0972 while 20D median error fell from 596.65 to 17.98.
Neither profile reached 1e-6 in those two Rosenbrock cases.

[Validation trials](benchmark/0.1853/de-sweep/check-runs.csv),
[totals](benchmark/0.1853/de-sweep/check-summary.csv) and
[per-instance results](benchmark/0.1853/de-sweep/check-cells.csv).
[Paired differences](benchmark/0.1853/de-sweep/paired.csv) report
selected minus baseline error within each seed. Negative favors selected.
The percentile intervals resample 20 pairs 10000 times per cell with
Python random.Random(642853), nearest ranks 250 and 9750. These intervals
are exploratory and conditional on the functions and parameters tested.

## Separate Rosenbrock check

The first validation exposed a loss on Rosenbrock. The grid suggested
testing F=0.5 and CR=0.9 for this coupled function. That pair had ten
strict hits in 10D and the lowest grid median error in 20D. Freeze this
[additional design](benchmark/0.1853/de-sweep/followup.json) on fresh
seeds and keep its results separate from the original selection.

| F / CR | 2D hits | 5D hits | 10D hits | 20D hits | Median error in 20D |
| --- | ---: | ---: | ---: | ---: | ---: |
| 0.8 / 0.9 | 20 | 20 | 0 | 0 | 443.05 |
| 0.35 / 0.1 | 20 | 0 | 0 | 0 | 19.50 |
| 0.5 / 0.9 | 20 | 19 | 19 | 0 | 6.60 |

Each cell has 20 trials. Holding CR at 0.9 and changing only F improved
10D median error from 0.00529 to 5.39e-14. The baseline retained one
more strict success in 5D. Large joint updates may help along the curved
valley, but this design cannot establish that mechanism.

[Follow-up trials](benchmark/0.1853/de-sweep/rosen-runs.csv),
[totals](benchmark/0.1853/de-sweep/rosen-summary.csv) and
[per-instance results](benchmark/0.1853/de-sweep/rosen-cells.csv).

## Reproduction

GCC 15.2.0 Release (-O3 -DNDEBUG), WSL2, working tree based on
325ae1e3435e6b64ff51cee97f46229fc1d4591d with the 6.4.2 changes.
Worker SHA-256 `05eb56f9f2def99e353a924a28e1a1de206164b9761b2efc56899072e6889612`.
Library SHA-256 `6f73c4e1c0bf4462b40034e182ef5ff0a1108c096eed020a9ca301392e549647`.
All 2160 trace files and the aggregate tables matched byte for byte
on a second pass. The original 160 DE control traces reproduced exactly with the default
options. For the selected pair, seed 185330, Sphere and Rosenbrock in
10D and 20D, the four trace hashes also matched MinGW-w64 x64 and
MSVC x86/x64. This cross-platform check covers those cases only.

Follow the [build instructions](../benchmarks/README.md). Use fresh
directories for each series. The follow-up explicitly uses the profiles
frozen above. Within each CSV, loose, medium and strict denote 1e-2,
1e-4 and 1e-6. Trial rows give first calls or an empty field for a miss.
Aggregate rows give counts. Repeated runs add no independent seeds.

```sh
worker=build/bench/benchmarks/gaul_benchmark
ref=docs/benchmark/0.1853/de-sweep
(cd "$ref" && sha256sum -c SHA256SUMS)
python3 -B benchmarks/continuous/de_sweep.py "$worker" build/grid --jobs 8
python3 -B benchmarks/continuous/de_pairs.py build/grid build/grid/paired.csv
python3 -B benchmarks/continuous/de_sweep.py "$worker" build/follow --rosenbrock --jobs 4
for file in build/grid/*.csv build/grid/design.json build/follow/*.csv build/follow/followup.json
do
    cmp "$file" "$ref/$(basename "$file")" || exit 1
done
```
