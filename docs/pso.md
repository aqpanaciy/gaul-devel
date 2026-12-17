# Particle swarm optimisation study for 0.1852

## Decision

Keep the sequential prototype in [tests/pso](../tests/pso) for further
evaluation. Defer a public interface. The swarm reached the Sphere target
with fewer median evaluations at 5, 10 and 20 dimensions, but it never
reached the Rosenbrock target above two dimensions. The study covers two
functions and one parameter set per algorithm. It cannot establish general
superiority or justify a stable set of defaults.

The [extended study](pso-extended.md) tests swarm size, acceleration and
velocity limits, adds rotated and multimodal functions and compares two
DE strategies at equal elapsed time. The [boundary study](pso-boundaries.md)
retains both profiles and follows each run to 200,000 evaluations.
The [diversity study](pso-diversity.md) tests feedback on inertia and
partial restarts when progress and population spread are both low.
The [hybrid study](pso-hybrid.md) compares local neighbourhoods,
alternative restart criteria and coordinate search on the selected profile.
The [local solver comparison](pso-local.md) gives coordinate search,
GAUL Simplex and GAUL Hill Climbing equal evaluation budgets.
The [budget study](pso-allocation.md) tests Simplex block lengths and
feedback on the share of evaluations assigned to local search.
The [continuation study](pso-continuation.md) tests short blocks and
live Simplex state in 20 and 40 dimensions.
The [switching study](pso-switching.md) compares adaptive solver choice
with fixed methods and alternating Simplex and Hill Climbing blocks.
The [joint study](pso-joint.md) combines budget feedback, solver choice
and Simplex continuation with Rebase.
The [independent seed validation](pso-validation.md) compares both
starting orders against matched alternation controls at 10D, 20D and 40D.
The [larger budget study](pso-million.md) follows the 20D and 40D runs
to one million evaluations with a checkpoint at 500,000.
The [search direction study](pso-geometry.md) tests Hill proposals with
adaptive covariance and step scaling on the rotated ellipsoid.
The [paired comparison](pso-race.md) tests standalone adaptive Hill
Climbing, PSO with and without Simplex, and CMA-ES on fresh rotations.
The [six-function study](pso-landscapes.md) compares these four
methods under the same evaluation and time limits on other landscapes.
The [restart study](pso-restarts.md) tests three responses to stagnation
on Schwefel and two variants of Rastrigin.

## Results

Each method receives 20,000 evaluations for each of 30 seeds per row.
Error is the minimum objective value seen. Both known optima have value
zero. A hit means error at most 1e-6. A paired win means strictly smaller
final error on the same initial points.

| Function | Dimensions | Median PSO error | Median DE error | PSO hits | DE hits | PSO wins |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Sphere | 2 | 1.04e-47 | 4.41e-109 | 30 | 30 | 0 |
| Sphere | 5 | 1.36e-36 | 2.85e-42 | 30 | 30 | 0 |
| Sphere | 10 | 7.53e-26 | 1.18e-20 | 30 | 30 | 30 |
| Sphere | 20 | 2.68e-15 | 1.87e-9 | 30 | 30 | 30 |
| Rosenbrock | 2 | 2.08e-20 | 0 | 30 | 29 | 1 |
| Rosenbrock | 5 | 0.0714 | 0.0336 | 0 | 9 | 15 |
| Rosenbrock | 10 | 2.720 | 4.248 | 0 | 0 | 24 |
| Rosenbrock | 20 | 13.728 | 14.486 | 0 | 0 | 22 |

On Sphere at 5 dimensions PSO usually reached the target earlier in terms
of median evaluation count, while DE finished with a smaller error on every
seed. On Rosenbrock at 10 and 20 dimensions PSO produced lower final errors
in 46 of 60 pairs. Neither method reached the target in those pairs.

The first-hit medians below include successful trials only. A dash means
there were no successes. Elapsed times cover the full budget even on hits.

| Function | Dimensions | PSO first hit | DE first hit | PSO ms | DE ms | PSO peak KiB | DE peak KiB |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Sphere | 2 | 1458 | 1061.5 | 2.13 | 12.51 | 2608 | 2722 |
| Sphere | 5 | 2879.5 | 3295 | 4.94 | 13.19 | 2608 | 2720 |
| Sphere | 10 | 4937 | 7055.5 | 9.60 | 14.10 | 2602 | 2728 |
| Sphere | 20 | 8965.5 | 14849 | 19.13 | 15.22 | 2612 | 2732 |
| Rosenbrock | 2 | 3598 | 1935 | 2.11 | 11.97 | 2548 | 2660 |
| Rosenbrock | 5 | — | 11889 | 5.01 | 13.34 | 2540 | 2658 |
| Rosenbrock | 10 | — | — | 9.91 | 14.44 | 2548 | 2668 |
| Rosenbrock | 20 | — | — | 19.70 | 15.76 | 2552 | 2664 |

GCC 15.2 Release, WSL2, Intel Xeon X5675, logical CPU 2. Each seed uses
five fresh processes per method with alternating order. Times include
initialization, evaluation, bookkeeping and teardown, excluding process
startup and report generation. Each cell reports the median of the 30
per-seed medians. Peak memory is Linux VmHWM for the process at the
end of the trial, including shared libraries. Other platforms report −1.
The host was shared. These times compare the two implementations with
different random generators, allocation strategies and callback costs.

A separate [Massif run](pso/memory.csv) with Valgrind 3.26.0 on seed zero
measured a peak combined stack, heap and heap overhead of 34,056–34,152
bytes for PSO and 104,592–116,176 for DE. PSO reserves fixed arrays for
40 particles and 20 dimensions. DE uses GAUL population machinery.
Both include the common driver. These totals do not predict memory use
for larger swarms.

## Parameter contract and protocol

* Minimize Sphere, the sum of squared coordinates, or Rosenbrock, the
  sum of 100(x[i+1] − x[i]²)² + (1 − x[i])² over consecutive pairs.
  The minimizers are the zero vector and the all-ones vector respectively.
  The domain is [−5, 5] in every coordinate.
* Use seeds 0 through 29. Each method generates the same 40 initial
  vectors in particle-major order from a private MT19937 stream, uniform
  on [−5, 5). Count those 40 scores and 499 full sweeps of 40 scores.
  Keep the first minimum on ties in the study record. Record the first
  one-based hit or zero, plus best errors after 40, 2,000, 10,000 and
  20,000 evaluations. No early stopping.
* PSO continues the MT19937 stream for initial velocities uniform on
  [−2, 2). Freeze the global best at the start of each sweep. Visit
  particles and coordinates in increasing order. For each coordinate
  draw independent r1 and r2 in [0, 1) and compute
  `v = 0.7298*v + 1.49618*r1*(personal-x) + 1.49618*r2*(global-x)`.
  Clip velocity to [−2, 2], advance x, then clamp x to the domain and
  zero velocity on overshoot. Update personal and recorded global bests
  only for strict decreases. The next sweep sees the improved global best.
* DE calls [ga_differentialevolution](../src/ga_de.c) with the
  DE/rand/1/exp configuration from [test_de.c](../tests/test_de.c),
  F = 0.5 and CR = 0.8. Seed GAUL's built-in random stream with the
  same integer for evolution. The evaluation callback clamps the trial
  chromosome to the domain and maximizes the negative objective. Identical
  initial points do not imply identical random draws during search.
* A possible future interface would accept a bounded objective callback
  with user data, per-axis bounds, evaluation budget, seed, swarm size,
  inertia, two acceleration factors and velocity cap. Return the best
  vector, objective, evaluations and first target hit. Before publication
  specify partial sweeps, invalid bounds, nonfinite scores, cancellation
  and memory ownership. The prototype exports no library symbols.

## Reproduction

Run from the root with a new build directory. Use a sequential build.
Omit taskset outside Linux. Python 3.9 or later and the standard library
are sufficient for the study.

```sh
cmake -S tests/pso -B build/swarm -G Ninja -DCMAKE_BUILD_TYPE=Release -DGAUL_BUILD_EXAMPLES=OFF
cmake --build build/swarm --target pso_study
ctest --test-dir build/swarm -R '^pso_' --output-on-failure
taskset -c 2 python3 -B tests/pso/compare.py build/swarm/pso_study --out build/swarm/results
python3 -B tests/pso/compare.py --verify docs/pso
python3 -B tests/pso/compare.py build/swarm/pso_study --verify docs/pso
```

The [480 records](pso/runs.csv) contain the best coordinates and
per-seed measurements. The [summary](pso/summary.csv) groups by function,
dimension and method. The offline verifier checks coverage, paired starts,
first hits, monotonicity and independently recomputes final errors.
With the executable it also replays every record and compares numerical
fields exactly except time and memory. Different floating-point settings
can change trajectories. The CTest smoke test checks two repetitions
at dimensions 2 and 20 with seed zero. The contract test covers
overshoots in both directions, velocity saturation, stationary particles,
the velocity equation, ties, worse candidates and both objective minima.

For the optional memory profile use a fresh directory on Linux.

```sh
mkdir build/swarm/mass
for f in sphere rosenbrock; do
  for n in 2 5 10 20; do
    for m in pso de; do
      valgrind --tool=massif --stacks=yes --peak-inaccuracy=0 \
        --massif-out-file=build/swarm/mass/$f-$n-$m build/swarm/pso_study "$m" "$f" "$n" 0
    done
  done
done
python3 -B tests/pso/memory.py build/swarm/mass build/swarm/memory.csv
```
