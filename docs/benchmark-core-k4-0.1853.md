# K4 · How much time goes into fitness?

GAUL baseline `9621c2df03d4445bfab028b972cfeaa048f9d901`. The
[standalone harness](../benchmarks/core/fitness/README.md) uses stock
GAUL and public callbacks. Results and checksums are available for
[GCC](benchmark/0.1853/core/k4/gcc/report.md) and
[MSVC](benchmark/0.1853/core/k4/msvc/report.md).

## Fixed work

Sequential Release runs on one Xeon X5675 host, GCC 15.2 under WSL2
and MSVC 19.52 x64 under Windows 10. Run each toolchain separately.
Each seed (12345678, 12450407, 12555136) starts a new process per mode
and cost. No preliminary evolution warm-up. Alternate the order of
native and delayed runs by seed. The confidence of a three-seed pilot
is limited. No performance threshold or quality ranking is implied.

Use three generations, Darwin, built-in PRNG, best-of-two selection,
two-point crossover at 0.9 and single-point mutation at 0.1. Measure
from entry into evolution through its return, including initial
population fill and scoring, excluding genesis and extinction. In the
climb case extend the clock through cloning and local search. No early
stop at the optimum. For every evaluation the delayed variant computes
256 dependent steps of `work = sin(work + 0.25)` from the score. Only
a volatile sink sees the extra result. The objective, decisions and
random stream must be unchanged.

- **OneMax64** counts bits and uses PARENTS_DIE, as in K1.
- **Rescore** changes to RESCORE_PARENTS. The sequential Darwin loop
  evaluates appended children before rescoring parents from rank zero.
  The classifier recognises that first parent and marks the remainder
  of the generation. Counts are checked against 3N rescored parents.
  This policy also changes survival and sorting costs.
- **Reject** returns FALSE after fully evaluating every tenth offspring.
  Rejection is a synthetic callback failure, independent of survival.
  Its calls and time are excluded from the successful offspring bin.
- **Climb** runs N iterations of GAUL next-ascent hill climbing on a
  scored clone of the best OneMax individual. The mutation copies the
  64-bit genome and flips the selected bit. The final population has
  one extra member. The local bin covers objective calls only.
- **Rosenbrock 20D** uses the suite's negative Rosenbrock value over
  [−5, 10]. **ZDT3 30D** uses [0, 1], both negated objectives and their
  sum for scalar ranking with PARETO_SET_SURVIVE. Both use GAUL's
  real-valued random seed and single-point randomisation operators,
  with clipping before scoring. Their operators and survival work can
  differ from the quality trials in sections 6.4 and 6.5.

## Accounting and checks

Use independent clean, counts, phases and trace executables. Clean
times determine throughput and scaling. The timed worker measures
each objective body once, including clipping and artificial work.
It estimates the interval between consecutive clock reads from 100000
empty pairs before evolution and subtracts one mean interval per call.
The estimated fitness share divides this adjusted sum by the same
worker's elapsed time. The remainder includes GAUL, callback dispatch,
bookkeeping, clock overhead and possible preemption. It is an estimate
of non-objective work. It cannot identify individual core hotspots.
Short callbacks are especially sensitive to timer resolution. Raw times
and the calibration are retained. The clean and timed runs are never
subtracted from one another.

Each platform completed 150 configurations in four modes (600 worker
processes). All 75 native/delayed pairs matched exactly at every
checkpoint, including the cumulative evaluation history and PRNG.
All 624 checkpoints per platform passed. At each size the sum of
disjoint counts equals the clean total. The ratio of timed to clean
median elapsed time ranged from 0.989 to 1.059 on GCC and 0.986 to
1.096 on MSVC. Some differences are within run-to-run variation.
The verifier rejected five corrupted bundles per platform, including
double counting, a changed PRNG fingerprint and inconsistent totals.
Valgrind reported zero errors on the GCC trace worker at N = 100,
seed 12345678, native climb, Rosenbrock and ZDT3.

Across compilers all 102 binary traces matched bit for bit. Exact
matches for Rosenbrock and ZDT3 were 16/24 and 2/24 respectively.
All PRNG checkpoints matched. A [callback replay](benchmark/0.1853/core/k4/differences.csv)
compared 72360 native evaluations per real case by call index.

- Rosenbrock had five differing input vectors (maximum absolute
  difference 2.22e−16) and identical scores throughout.
- ZDT3 had one differing input vector (1.11e−16) and 323 differing
  score records (maximum absolute difference 1.78e−15). Differences
  also occur on identical inputs in the initial population. They are
  consistent with floating-point evaluation differences. The replay
  does not isolate a particular math library routine.

These cross-platform differences were retained without relaxing the
within-platform equality check. No large coordinate divergence was
observed over three generations. Longer trajectories remain untested.

## Results

Median clean milliseconds and estimated fitness share, native → 256
additional sine calls. All rows except the first and last use N = 2000.

| Workload | Evaluations | GCC ms | GCC fitness % | MSVC ms | MSVC fitness % |
|---|---:|---:|---:|---:|---:|
| OneMax 100 | 670 | 1.19 → 5.76 | 13.23 → 80.95 | 1.13 → 5.96 | 13.59 → 83.43 |
| OneMax | 13400 | 100.01 → 189.12 | 3.41 → 48.72 | 119.03 → 215.39 | 2.66 → 46.32 |
| Rescore | 19400 | 254.96 → 381.83 | 1.97 → 34.70 | 245.09 → 382.74 | 1.90 → 37.76 |
| Reject | 13400 | 100.91 → 190.32 | 3.42 → 48.49 | 121.29 → 217.65 | 2.60 → 45.86 |
| Climb | 15400 | 100.51 → 203.22 | 3.95 → 52.04 | 119.64 → 230.36 | 3.03 → 49.71 |
| Rosenbrock | 13400 | 90.05 → 179.03 | 1.88 → 50.53 | 113.22 → 210.76 | 1.83 → 47.10 |
| ZDT3 | 13400 | 252.17 → 342.35 | 0.75 → 26.58 | 243.02 → 344.54 | 0.82 → 29.07 |
| OneMax 5000 | 33500 | 551.45 → 773.84 | 1.58 → 29.80 | 686.61 → 926.76 | 1.16 → 27.02 |

Selected disjoint bins at N = 2000. Times are median adjusted
milliseconds per bin, native → delayed. Rows from different workloads
must not be added together.

| Case and phase | Calls | GCC ms | MSVC ms |
|---|---:|---:|---:|
| OneMax initial | 2000 | 0.52 → 13.96 | 0.47 → 15.01 |
| OneMax offspring | 11400 | 2.92 → 78.45 | 2.71 → 85.64 |
| Rescore parents | 6000 | 1.55 → 41.67 | 1.46 → 45.15 |
| Rejected offspring | 1140 | 0.29 → 7.83 | 0.27 → 8.56 |
| Climb local | 2000 | 0.49 → 13.80 | 0.47 → 15.07 |

In the rejection case 2000 initial, 10260 successful offspring and 1140
failed evaluations account for all 13400 calls. Local search adds
exactly 2000 calls. Its initial clone already has a valid score.

## Interpretation for 0.1855

At N = 100 the added work dominates OneMax. At N = 5000 about
70–73% of the delayed run is still outside the objective. From 1000
to 2000 the native OneMax median grows 3.33× on GCC and 3.49× on MSVC
while calls only double. This is consistent with the lookup and
removal costs in [K3](benchmark-core-k3-0.1853.md). The remaining
share includes more than those operations.

Use both costs when assessing core improvements. At N = 2000 the
delayed ZDT3 runs spend roughly 71–73% outside scoring, compared
with 49–53% for delayed Rosenbrock. Preserve the separate policy
and objective measurements. An improvement to OneMax bit counting
alone does not imply a gain for a real objective or Pareto selection.
The synthetic delay is a controlled sensitivity test, not a model
of every expensive application.
