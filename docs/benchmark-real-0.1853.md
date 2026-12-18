# Continuous benchmarks and local solver costs (6.4)

This is the historical 6.4 control. Use checkout d05763b for the replay
commands below. For the corrected algorithm see the
[binomial DE comparison](de-binomial-0.1853.md).

The [runner](../benchmarks/README.md) implements the four v1 minimization
tasks from the [specification](benchmark-suite.md). The C evaluator rejects
invalid dimensions, nonfinite inputs and domain violations. GA and DE clip
finite overshoots in place, count repaired coordinates and negate the cost
once for fitness. Sequential PSO uses native minimization and Clamp. The
trace keeps raw objective values and the earliest incumbent at equal cost.

## Design

Use dimensions 2, 5, 10 and 20, seeds 185310 through 185319 and 100000
objective calls per trial including initialization. All 160 combinations
of task, size and seed started from matching ordered sets of 100 points
across the three algorithms. The study checks the hashes before reporting
any comparison. The first 100 evaluations use the same uniform distribution
and coordinate rounding as GAUL PSO. Subsequent random draws may differ.
The trial continues through the budget after reaching any target.

- GA uses tournament selection, complementary blend crossover with a
  separate uniform weight in [-0.5, 1.5) per coordinate, and single-axis
  Gaussian mutation with standard deviation 10% of the domain width.
  Crossover and mutation ratios are 0.9 and 0.1. Parents die.
- DE uses the GAUL 0.1852 implementation of rand/1/bin with F=0.8.
  The requested CR is 0.9. See the limitation below.
- Sequential PSO uses Classic with 100 particles, inertia 0.7298,
  cognitive and social coefficients 1.49618, a velocity limit of 20%
  of the domain width and no restart. The worker checks the best position,
  value and evaluation count against the public result API.

Each configuration is a pilot choice. There was no parameter tuning.
The 480 trials cost 48 million objective calls. Several independent
processes ran concurrently, so exclude timing from the comparison.

## Outcomes

Number of trials reaching each absolute error threshold out of 160 per
method, with equal weight per instance and seed.

| Method | 1e-2 | 1e-4 | 1e-6 |
| --- | ---: | ---: | ---: |
| GA | 112 | 103 | 95 |
| GAUL DE | 100 | 90 | 80 |
| PSO | 118 | 110 | 109 |

Strict hits by function, each out of 40.

| Function | GA | GAUL DE | PSO |
| --- | ---: | ---: | ---: |
| Sphere | 40 | 30 | 40 |
| Rosenbrock | 0 | 0 | 10 |
| Rastrigin | 15 | 20 | 19 |
| Ackley | 40 | 30 | 40 |

PSO reached the strict target most often in this matrix. On Sphere and
Ackley GA reached it in fewer median calls than PSO at every size. At
20D the Sphere medians were 14332.5 and 17980 calls respectively.
On Rosenbrock all ten strict PSO hits were in 2D. No method reached the
strict target on Rosenbrock from 5D onward or on Rastrigin in 20D.
At 20D the median Rosenbrock errors were 16.93, 24.01 and 10.37 for
GA, DE and PSO. Rastrigin medians were 2.98, 77.63 and 24.38.

Read the [individual trials](benchmark/0.1853/continuous/real-runs.csv)
and [instance summaries](benchmark/0.1853/continuous/real-summary.csv)
together. Loose, medium and strict denote 1e-2, 1e-4 and 1e-6. Trial
columns give one-based first hits or an empty field for misses. Summary
columns give counts. Near-zero differences below numerical precision
should not be used to rank methods. Ten seeds per cell support exploratory
comparisons only. Keep the 100 research seeds independent.

## DE limitation

In [ga_de.c](../src/ga_de.c), the RAND branch of binomial crossover
forces a random starting coordinate and then calls random_boolean()
without consulting crossover_factor. Its loop tests the starting
coordinate again before advancing. The final coordinate in the cyclic
traversal stays inherited from the target. In 2D only one coordinate
can change through this operation.

Two isolated workers requesting CR=0 and CR=1 gave identical deterministic
event streams on Rosenbrock at both 2D and 20D, seed 185310, 100000 calls.
The check excluded the final process memory reading. The defect limits
interpretation of DE results to the existing GAUL implementation. A change
to CR handling or coordinate traversal needs separate regression tests,
a new configuration ID and fresh measurements. Preserve these controls.

## Local cost probe

[Measured calls](benchmark/0.1853/continuous/local.csv) use Sphere at
the all-ones vector, seed 185310, and 20 native iterations. Each row
reports objective callbacks, gradient callbacks, additional probes and
the sum of objective callbacks and probes. The probe counts trial points
even if rejected. It does not compare solution quality.

| Method | 2D | 5D | 10D | 20D |
| --- | ---: | ---: | ---: | ---: |
| SA | 21 | 21 | 21 | 21 |
| Simplex | 40 | 47 | 42 | 48 |
| SD, analytic | 23 | 23 | 23 | 23 |
| SD, numerical | 107 | 233 | 443 | 863 |

SA needs one initial evaluation and one per iteration in this setup.
Simplex initializes n+1 vertices. Its reflection, expansion, contraction
and shrink paths have different costs. Both SD runs requested 21 gradients.
The analytic gradient of negative Sphere is -2x. The numerical version
uses two probes per axis per gradient, clipping the stencil to the box.
At 20D this adds 840 calls. SD line search can also retry within a step.

SA can use an iteration limit adjusted for initialization. Simplex and SD
require a gate at every objective and finite-difference probe. Their
internal loops can continue after a failed callback, so an iteration hook
alone cannot enforce an exact budget. Define common starting points,
partial-step semantics and separate analytical gradient accounting before
including local methods in fixed-budget rankings.

## Reproduction

GCC 15.2.0 Release (-O3 -DNDEBUG), WSL2, working tree based on
92fb87ffba1f287209efa17371d2b0f5e3e32ae8 with the 6.4 changes.
The final worker SHA-256 was
`8b61a2fccfe032268253f67fc4bf7c40eadd085f576db7406794dfb887ccbe5d`
and the library SHA-256 was
`5e7f5e5b1ed10acb188486f95313284346eaeb2a06e078f5aa0c9323087c5cd6`.
The original 480 traces matched byte for byte on repeat. After labeling
the legacy DE rule explicitly, all 480 trials reproduced the same events
apart from configuration IDs. Both compact CSV tables matched exactly.

Use the [build instructions](../benchmarks/README.md) and a fresh output
directory. Each worker uses one thread. The example runs three workers.

```sh
ctest --test-dir build/bench -R benchmark_ --output-on-failure
OMP_NUM_THREADS=1 build/bench/benchmarks/benchmark_cost > build/local.csv
python3 -B benchmarks/continuous/study.py build/bench/benchmarks/gaul_benchmark build/real --jobs 3
ref=docs/benchmark/0.1853/continuous
(cd "$ref" && sha256sum -c SHA256SUMS)
cmp build/real/real-runs.csv "$ref/real-runs.csv"
cmp build/real/real-summary.csv "$ref/real-summary.csv"
cmp build/local.csv "$ref/local.csv"
```

Exact floating-point replay is scoped to the same build and math library.
Across platforms test analytic fixtures with absolute plus relative
tolerance 1e-12 each and verify bounds, direction, hits and budget invariants.
