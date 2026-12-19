# GAUL Benchmark Suite specification v1

Use the [0.1852-0 candidate baseline](benchmark-release-0.1852.md) for
comparisons with 0.1853. The [historical pilot](benchmark-baseline-0.1852.md)
preserves results before the Polynomial bounds fix.
The [0.1853 acceptance report](benchmark-acceptance-0.1853.md) covers the
eleven task adapters, common runner, front metrics and core controls.
The pilot measures historical examples under their own rules.

See the [0.1853 handoff](benchmark-handoff-0.1853.md) for the frozen pilot
matrices, replay results and exclusions. The [runner guide](../benchmarks/README.md)
describes the binary, real and ZDT profiles and their artifacts. See the
[binary replay and Trap-5 pilot](benchmark-binary-0.1853.md) and the
[real pilot and local solver costs](benchmark-real-0.1853.md). Use the
[corrected binomial DE baseline](de-binomial-0.1853.md) for current runs. The
[DE parameter study](de-parameters-0.1853.md) uses separate tuning and
validation seeds. The [adaptive DE study](de-adaptive-0.1853.md) compares
three parameter controllers on fresh seeds and isolates donor effects.
See the [rotation study](de-rotation-0.1853.md) for paired JADE and
SHADE measurements with wall-clock deadlines.
The [basis study](de-basis-0.1853.md) tests covariance crossover,
adaptive switching and restarts on coupled functions.
The [recovery study](de-recovery-0.1853.md) measures axis alignment
and charges all curvature probes to the optimizer's evaluation budget.
See the [robustness study](de-robustness-0.1853.md) for noise, scaling
and deadline tests of the recovered frame.
The [scaling study](de-scaling-0.1853.md) compares population sizes
and finite-difference costs on larger budgets.

## Four questions

| Level | Evidence | Acceptance |
| --- | --- | --- |
| Correctness | Small exhaustive instances, operator tests, bounds, ties, six survival policies, failed scores, PRNG state | Exact discrete answers and valid structures. Test empty and short populations. |
| Reproducibility | Initial population, objective calls, champions, final population and stream state where exposed | Repeat a sequential build with the same inputs. Investigate differences before replacing a reference. |
| Effectiveness | First hits, final errors, diversity and elapsed time across seeds | Report uncertainty and censored attempts. A single stochastic miss is an outcome. |
| Comparison | Algorithms, releases, operators or PRNGs | Change one factor. Match instances, constraints, budgets, target and initialization policy. |

## Task registry

Each ID below carries version 1. Indexing starts at 1. Store raw objective
values. Negate minimization objectives once when adapting to GAUL maximization.
Require exact input length and valid binary symbols. Reject nonfinite or
out-of-domain input in the evaluator. The default real-valued adapter clips
each finite overshoot to the nearest endpoint before evaluation and records
the repair count. Solver-specific policies such as reflection have separate
configuration IDs.

### Binary maximization

| ID | Score | Independent checks |
| --- | --- | --- |
| onemax | sum of bits | 10101010 gives 4, 11111111 gives 8 |
| leadingones | number of consecutive ones before the first zero | 01111111 gives 0, 11101111 gives 3 |
| royalroad8 | 8 per complete, disjoint all-one block of 8, zero otherwise | 16 ones followed by 16 zeros gives 16. A single missing bit costs 8. |
| trap5 | sum over disjoint blocks of 5. For u ones, contribute 5 if u=5, otherwise 4-u | 00000 gives 4, 11110 gives 0, 11111 gives 5 |

Use lengths 32, 64, 128 and 256, except 30, 65, 130 and 255 for trap5.
Reject partial blocks. Enumerate all 256 and 32 block inputs. All ones
attain the length n for each task. Error is n minus best score. The
historical hierarchical Royal Road with gaps has a separate ID.

### Real minimization

Use n in {2,5,10,20}, identical closed bounds per axis, radians and
double arithmetic. Sum over all axes unless specified.

| ID | Bounds | Cost | Optimum and independent check |
| --- | --- | --- | --- |
| sphere | [-5.12,5.12] | sum x_i^2 | 0 at zero, (1,-2) gives 5 |
| rosenbrock | [-5,10] | sum for i=1..n-1 of 100(x_(i+1)-x_i^2)^2 + (1-x_i)^2 | 0 at all ones, (0,0) gives 1, (1,0) gives 100 |
| rastrigin | [-5.12,5.12] | 10n + sum (x_i^2 - 10 cos(2 pi x_i)) | 0 at zero, (1,-2) gives 5, (0.5,0) gives 20.25 |
| ackley | [-32.768,32.768] | -20 exp(-0.2 sqrt(mean(x_i^2))) - exp(mean(cos(2 pi x_i))) + 20 + e | 0 at zero, (1,1) gives 3.625384938440364 |

Check minima, endpoints and independent fixtures with absolute plus
relative tolerance 1e-12 each for these analytical checks. Use absolute
error from the known optimum for targets 1e-2, 1e-4 and 1e-6. Preserve
the original score even near zero. Existing exact trajectory checks keep
their own rules. These unshifted functions do not reproduce the BBOB suite.

### Two-objective minimization

Use the [ZDT definitions](https://pymoo.org/problems/multi/zdt.html).
Set n=30, x in [0,1]^30, f1=x_1, g=1+9 mean(x_2..x_30), t=f1/g.
Both costs are minimized. The zero tail gives the candidate front.

| ID | f2 | Check with x_1=0.25 and zero tail |
| --- | --- | --- |
| zdt1 | g(1-sqrt(t)) | 0.5 |
| zdt2 | g(1-t^2) | 0.9375 |
| zdt3 | g(1-sqrt(t)-t sin(10 pi f1)) | 0.25 |

All three give (0,10) at x_1=0 with all other coordinates one.
Use (-f1,-f2) in the GAUL objective vector and -(f1+f2) for scalar
ranking, preserving ties. Compare BEST_SET_SURVIVE and PARETO_SET_SURVIVE.
Record actual population size, nondominated size before and after removing
exact duplicates, and duplicate fraction. Neither survivor policy promises
a fixed size. Use the complete evaluated archive up to each checkpoint for
quality metrics and report the surviving front separately.

Reference v1 samples x_1=i/100000 for i=0..100000 with zero tail. Keep
only strict new minima of f2 in increasing i, comparing before rounding.
Store ASCII rows `%.10f,%.10f\n` without header, LF and decimal point.
Freeze one generated file per task and publish its SHA-256 before Research.
Expected counts are 100001, 100001 and 26574. ZDT3 has five runs of
consecutive retained indices starting at 0, 18223, 40932, 61840 and 82334.
Do not connect gaps. Report how many segments have a reference point
within Euclidean distance 0.01 of an approximation.

Calculate [quality indicators](https://pymoo.org/misc/indicators.html)
on unique nondominated raw points without per-run rescaling.

- HV is the union area of rectangles from each point to (1.1,1.1).
  Ignore empty rectangles. The singleton (0.1,0.1) covers area 1.
- GD and IGD use the arithmetic mean of nearest Euclidean distances
  from approximation to reference and vice versa, respectively.
- Spread uses sorted consecutive distances d and their mean m.
  Let E be the sum of distances from the two extreme approximation
  points to the corresponding reference extremes. Report
  `(E + sum abs(d-m))/(E + count(d)*m)`. For ZDT3 assign points to
  the nearest reference segment, breaking ties by index. Compute Spread
  per segment and report coverage separately.
- Empty approximation gives HV zero and missing distances and Spread.
  A singleton has defined distances and missing Spread. Use missing for
  zero denominators. Test duplicates, shifted and incomplete sets, exact
  reference sets (GD=IGD=0) and overlapping rectangles.

See the [ZDT pilot](benchmark-zdt-0.1853.md) for frozen v1 references,
matched-budget results, resource stops and survivor growth.
The [bounded selection study](benchmark-zdt-bounded-0.1853.md) compares
maximum minimum distance and NSGA-II on the same inputs.
The [hybrid study](benchmark-zdt-hybrid-0.1853.md) fixes the mutation
share at 10% and uses an independent seed block for two batch sizes.
See the [equal-time comparison](benchmark-zdt-time-0.1853.md) for
20 and 150 ms deadlines and the cost of exact Maximin truncation.
The [scaling study](benchmark-zdt-scaling-0.1853.md) compares 100 to
1000 survivors at equal evaluation and generation counts and isolates
the effects of first-front size and objective cost.

## Run contract

Use one process per sequential trial and a private output directory.
Default population is 100 where applicable. Default budget B is 100000
objective calls. Give each configuration a versioned ID covering algorithm,
representation, operators, probabilities, survivor mode, RNG, repair,
gradient and stopping policies. The built-in generator is the default.
Request MT19937 explicitly and verify isolation. Reject unsupported
combinations before drawing random values. Store seeds and their SHA-256
before running. Reserve 185199 for pilot warm-up and 185200..185209 for
the pilot only. Use separate tuning and holdout sets.

Count initialization, rejected candidates, rescoring, local search and
finite-difference probes. A vector evaluation costs one. Count analytical
gradients separately. A cache hit without an objective call costs zero.
Never start call B+1. If B is smaller than the initial population, score
only its prefix. A partial batch contributes evaluated candidates to the
archive but never a fictitious completed generation. At B=0 record zero
calls and no score. Record the first qualifying call (one-based), including
ties. Record incumbent changes, completed generations and checkpoints at
1, 100, 1000, 10000 and B when reached. Retain the earliest tied incumbent.
Continue through the budget for fixed-cost comparisons. Label early-stop
and native-limit series separately. Record both termination and target hits.

Failed callbacks and nonfinite scores count as calls. Stop on failure,
invalid state, extinction or the predeclared resource cap. Default limits
are 1 GiB resident memory and 10000 live individuals per trial. Record
limits and observed usage. Preserve partial evidence and error details.
Exclude invalid and resource-limited trials from performance estimates
and report their counts. Never retry under the same run ID. For ZDT use
front quality at matched budgets without an implicit scalar success rule.

## Data interchange

The [statistics pilot](benchmark-statistics-0.1853.md) implements
fixed-budget series validation, offline replay, target and distribution
summaries, paired effects and serial cost projections.

Use UTF-8, LF, CSV headers, decimal point, 17 significant digits for
binary64 round trips, empty cells for unavailable fields and integer
counts. Arrays in a CSV cell use space-separated values or a bit string.
The key is (configuration, instance, seed, replicate). Reject duplicate
keys, missing planned rows and mismatched versions. Do not mix timed and
deterministic comparisons. The [pilot](benchmark-baseline-0.1852.md)
uses a single instance and replicate and a reduced scalar schema.

| File | Required fields or content |
| --- | --- |
| manifest.json | Schema, source SHA, configuration and seed hashes, environment, flags, CPU, threads, warm-ups, repeats, timing scope, binary hashes, commands and input versions |
| runs.csv | Key, objective version, budget, calls, gradients, status, first hits, best and final error, seconds, population size, diversity and failure details |
| trace.csv | Key, calls, generation if available, incumbent score and genome. Include initial and final population and stream digests where exposed. |
| front.csv | Multiobjective only. Key, calls, set kind, member ID, f1, f2, multiplicity, reference version and hash |
| summary.csv | Configuration, sample counts, invalid outcomes, target, successes, interval, ERT and distribution summaries |
| report.md | Comparability, exclusions, uncertainty, costs, repeat commands and deviations |
| SHA256SUMS | Lowercase SHA-256, two spaces, relative path for every other archived file |

Report success per target with a two-sided 95% Wilson interval (z=1.959964).
For valid trials report median, arithmetic mean, sample SD, min and max
for calls, errors, time and diversity. Summarize first-hit costs over
successes only. ERT is the sum of successful first hits and actual costs
of valid misses divided by the number of successes. Hits at 100 and 200
plus a miss at 600 give 450. With zero hits, ERT and hit times are missing.
With zero valid trials, rates and intervals are also missing. Report
normalized pairwise Hamming distances or RMS distances scaled by axis
widths. For paired effects reuse the same initial populations, bootstrap
the paired median difference over 10000 resamples and report percentile
2.5% and 97.5% limits with the resampling seed. Equal PRNG seed numbers
alone do not establish pairing.

## Profiles for 0.1853

The [K1 evolution study](benchmark-core-k1-0.1853.md) measures fixed
generations in separate processes. Its resource limits, build modes and
timing data are independent of the quality profiles below.
The [K2 sorting and survival study](benchmark-core-k2-0.1853.md)
separates sort costs, survival costs and three-generation OneMax time.
The [K3 entity lifecycle study](benchmark-core-k3-0.1853.md) measures
ID and rank scans, pointer shifts, memory retention and logging costs.
The [K4 fitness cost study](benchmark-core-k4-0.1853.md) separates
initial scoring, accepted and rejected offspring, parent rescoring
and local search at fixed work.
The [K5 trajectory study](benchmark-core-k5-0.1853.md) compares
individual events, ranked populations and generator state across
builds, including save and resume for selected binary workloads.
The [K6 regression study](benchmark-core-k6-0.1853.md) checks
compatible counters, event streams and paired timings against
versioned controls. Its timing policy is local to the pilot.

The [CI and portability guide](benchmark-portability-0.1853.md)
records profile triggers, control provenance, exact binary comparisons
and task-specific tolerances for independent score checks.

| Profile | Trigger and design | Time goal |
| --- | --- | --- |
| Smoke | Every push and PR. All eleven small fixtures, schema and budget checks, one seed 185300, B=1000 | 1 minute |
| Regression | Manual and release candidates. Smallest and largest registered sizes, seeds 185310..185319, fixed references, B=100000 | 5-15 minutes |
| Research | Manual or scheduled. All sizes, 100 seeds 185400..185499 per approved combination, B=100000 | Hours |

Publish the exact matrix before execution. Start with binary GA, real GA
and DE, then sequential PSO and measured local solvers with equivalent
budgets. Evaluate ZDT with both survivor modes. ACO needs a graph task.
Fail CI on broken invariants, excess calls and deterministic regressions.
Review statistical changes on an independent series before adopting any
quality threshold. Revisit runtime goals after timing the new adapters.
