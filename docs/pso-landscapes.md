# Four optimizers on six test functions

CMA-ES reached error ≤ 1e-6 most often at every budget. Its 67 hits
at 100,000 evaluations were also its final total. PSO + Hill improved
from 40 to 58 hits over the remaining 400,000 evaluations and had the
lowest mean rank at both final budgets. The two criteria favor different
methods because several functions remain unsolved even when the methods
differ substantially in residual error.

## Results

The budget table shows **hits out of 144 / mean rank** (lower rank wins).
The two function tables show **hits out of 12 / median error**.
The median includes hits. Errors below the target reflect the first
successful evaluation and carry no additional credit.

| Budget | Hill | PSO + Hill | Hybrid | CMA-ES |
|---|---:|---:|---:|---:|
| 50000 calls | 17 / 3.403 | 24 / 2.229 | 24 / 2.319 | 57 / 2.049 |
| 100000 calls | 21 / 3.413 | 40 / 2.153 | 38 / 2.208 | 67 / 2.226 |
| 200000 calls | 27 / 3.438 | 49 / 2.076 | 43 / 2.139 | 67 / 2.347 |
| 500000 calls | 27 / 3.472 | 58 / 2.014 | 62 / 2.035 | 67 / 2.479 |
| 25 ms | 4 / 2.885 | 9 / 2.229 | 7 / 2.163 | 22 / 2.722 |
| 100 ms | 17 / 3.278 | 30 / 2.056 | 22 / 2.236 | 33 / 2.431 |
| 250 ms | 17 / 3.389 | 34 / 2.108 | 34 / 2.163 | 57 / 2.340 |
| 500 ms | 21 / 3.396 | 44 / 2.010 | 43 / 2.135 | 57 / 2.458 |

### 500,000 evaluations

| Function | Hill | PSO + Hill | Hybrid | CMA-ES |
|---|---:|---:|---:|---:|
| Rosenbrock 20D | 10 / 9.804e-7 | 7 / 9.863e-7 | 7 / 9.919e-7 | 12 / 9.316e-7 |
| Rosenbrock 40D | 10 / 9.932e-7 | 10 / 9.942e-7 | 10 / 9.953e-7 | 10 / 9.799e-7 |
| Rastrigin 20D | 0 / 114.9 | 6 / 0.4975 | 10 / 9.796e-7 | 0 / 35.82 |
| Rastrigin 40D | 0 / 268.1 | 0 / 7.462 | 0 / 7.462 | 0 / 80.59 |
| Shifted Rotated Rastrigin 20D | 0 / 161.2 | 0 / 17.91 | 0 / 17.91 | 0 / 29.35 |
| Shifted Rotated Rastrigin 40D | 0 / 290.5 | 0 / 58.70 | 0 / 56.71 | 0 / 68.65 |
| Ackley 20D | 0 / 7.064 | 12 / 9.679e-7 | 12 / 9.679e-7 | 12 / 9.571e-7 |
| Ackley 40D | 0 / 7.667 | 12 / 9.913e-7 | 12 / 9.905e-7 | 12 / 9.650e-7 |
| Griewank 20D | 2 / 0.01109 | 3 / 0.01722 | 3 / 0.01722 | 10 / 9.536e-7 |
| Griewank 40D | 5 / 0.007396 | 8 / 9.909e-7 | 8 / 9.922e-7 | 11 / 9.601e-7 |
| Schwefel 20D | 0 / 3486 | 0 / 710.6 | 0 / 592.2 | 0 / 2813 |
| Schwefel 40D | 0 / 7338 | 0 / 2112 | 0 / 2122 | 0 / 5459 |

### 500 ms

| Function | Hill | PSO + Hill | Hybrid | CMA-ES |
|---|---:|---:|---:|---:|
| Rosenbrock 20D | 10 / 9.804e-7 | 7 / 9.863e-7 | 7 / 9.919e-7 | 12 / 9.316e-7 |
| Rosenbrock 40D | 4 / 0.004522 | 2 / 4.064 | 1 / 6.754 | 0 / 21.63 |
| Rastrigin 20D | 0 / 114.9 | 2 / 1.990 | 2 / 2.985 | 0 / 35.82 |
| Rastrigin 40D | 0 / 268.1 | 0 / 39.30 | 0 / 38.32 | 0 / 80.59 |
| Shifted Rotated Rastrigin 20D | 0 / 161.2 | 0 / 22.39 | 0 / 23.38 | 0 / 29.35 |
| Shifted Rotated Rastrigin 40D | 0 / 290.5 | 0 / 78.10 | 0 / 80.09 | 0 / 68.65 |
| Ackley 20D | 0 / 7.064 | 12 / 9.679e-7 | 12 / 9.679e-7 | 12 / 9.571e-7 |
| Ackley 40D | 0 / 7.667 | 11 / 9.913e-7 | 11 / 9.905e-7 | 12 / 9.650e-7 |
| Griewank 20D | 2 / 0.01109 | 2 / 0.01722 | 2 / 0.01722 | 10 / 9.536e-7 |
| Griewank 40D | 5 / 0.007396 | 8 / 9.909e-7 | 8 / 9.922e-7 | 11 / 9.601e-7 |
| Schwefel 20D | 0 / 3486 | 0 / 710.6 | 0 / 710.6 | 0 / 2813 |
| Schwefel 40D | 0 / 7338 | 0 / 3760 | 0 / 3790 | 0 / 5459 |

## Choosing a method

- **Griewank and Ackley.** At 500,000 calls CMA-ES solved 21 of 24
  Griewank cases against 11 for either swarm. Both swarms and CMA-ES
  solved every Ackley case. Standalone Hill missed all 24 on Ackley.
- **Rosenbrock.** CMA-ES led with 22 of 24 at 500,000 calls. Under
  500 ms it solved every 20D case but none in 40D. Standalone Hill
  solved four 40D cases and had the lowest median error there.
- **Rastrigin.** All four extra hits for Hybrid over PSO + Hill at
  500,000 calls came from 20D. At 500 ms both had two hits in 20D.
  No method solved 40D. Both swarms reduced median error to 7.46
  there at 500,000 calls, compared with 80.6 for CMA-ES.
- **Shifted Rotated Rastrigin and Schwefel.** No method hit the target.
  Both swarms had smaller median errors than CMA-ES at 500,000 calls.
  On the rotated 40D task the order reversed at 500 ms. On Schwefel
  both swarms retained an advantage over CMA-ES at both final budgets.

Across paired cases PSO + Hill beat CMA-ES 71 times, lost 23 and tied
50 at 500,000 calls. At 500 ms the counts were 71, 35 and 38.
Against Hybrid the same comparisons gave 32, 32 and 80 by calls and
44, 28 and 72 by time. Keep PSO + Hill as the simpler swarm baseline.
Retain Hybrid for further Rastrigin trials and CMA-ES as a strong
reference for reaching a strict target. These are descriptive results
with 12 seeds and one rotated instance per dimension.

Of 144 primary CMA-ES runs, 41 needed a covariance adjustment and
seven reached the step cap, all seven on Schwefel. Counts cover each
entire primary run, which can extend beyond one of its two limits.

## Protocol

Retain the four solvers from the [rotated ellipsoid comparison](pso-race.md).
Standalone Hill uses full covariance and success feedback. PSO + Hill
keeps adaptive allocation and uses only Hill for local search. Hybrid
also switches between Hill and Simplex with Hill first and Simplex
Rebase. CMA-ES uses the positive-weight C implementation, with the
numerical safeguards below. There are no independent algorithm restarts.
The two swarm policies retain the same partial restart on collapse.

Each method pays for the same 20 initial points. Hill and CMA-ES start
from the best one. Use 12 fresh seeds (140–151) per function and
dimension, 20D and 40D. Each method has 144 cases. A hit is an error
of at most 1e-6. Retain the best point through the first hit. Score a
point only if its evaluation finished by the relevant limit. Snapshot
at 50k, 100k, 200k and 500k calls and 25, 100, 250 and 500 ms. The two
types of limit apply separately. For instance, a score at 600 ms can
still count at 500k calls but cannot enter the 500 ms result.

### Functions

All methods work in [−5, 5] per coordinate. This keeps initial steps,
velocity limits and clipping comparable in relative units. Use the
existing GAUL study definitions of Rosenbrock, Rastrigin and Ackley
on this box. Shifted Rotated Rastrigin subtracts the alternating
(+1.25, −1.25, …) shift, applies the original reflection across the
hyperplane perpendicular to the all-ones vector and flips the first
axis. There is one such rotation per dimension, held fixed across seeds.

For Griewank convert each internal coordinate x to y = 120x, giving
[−600, 600]. Evaluate 1 + sum(y²)/4000 minus the product of
cos(yᵢ/√i) with indices starting at one. For Schwefel 2.26 use y = 100x
in [−500, 500] and sum 418.9828872724337 − y sin(√|y|). Clamp negative
roundoff to zero. The full precision offset avoids a residual from
rounding the optimum that would exceed the hit threshold. See the
[benchmark definitions and domains](https://www.mdpi.com/2076-3417/11/8/3461)
and the [Schwefel optimum](https://www.mdpi.com/2306-5729/7/4/46).
Archived points are in internal coordinates.

### Numerical safeguards

Pilot runs exposed a negative covariance eigenvalue at roundoff scale
on a Griewank plateau and unbounded growth of CMA-ES steps when ranking
clipped points on Schwefel. Discard all pilot results. In the measured
implementation each eigensystem refresh adds the smallest nonnegative
diagonal shift needed to bound the condition number at 1e12. A clearly
indefinite matrix still fails the check. Limit the largest sampling
standard deviation to 5. When the longest principal scale exceeds 1e10
or falls below 1e-10, move that factor into the global step and adjust
the covariance and its path consistently, preserving the sampling law.

The lifts and caps fields count these shifts and step limits in the
whole run. Each checkpoint row repeats the same run totals. These
safeguards prevent numerical failure but cannot resolve stagnation.
CMA-ES results depend on the clipping rule, lack of restarts and
eigensolver cost. They apply to this implementation.

### Timing and analysis

Use GCC 15.2 Release on Ubuntu 26.04 under WSL2 on the Xeon X5675.
Run six serial workers concurrently on logical CPUs 0, 2, 4, 6, 8
and 10, one per reported physical core. Every method and repeat for
the same seed runs on the same core. Each worker warms all four methods
on a separate seed and shuffles case and method order within repeats.
This differs from the single-worker load of the ellipsoid study.
Compare times within this experiment.

The first run records both budget types. Two more runs record only
wall-clock checkpoints. This gives 1,728 measured processes and 9,216
records. The solver clock includes initialisation and all evaluations
but excludes process launch and file I/O. Time scores are the median
error of three repeats for each seed. A timed hit requires at least
two repeats to reach the target. Raw hits in the summary count
individual records. The independent unit for a within-function
comparison is a seed. Do not treat repeats as additional seeds.

Rank the four methods within each case. Treat hits as tied and use a
relative tolerance of 1e-10 to avoid ranking roundoff differences at
the same local minimum. Lower mean rank is better. Aggregate hit counts
give each case one vote. Median errors are computed per function in
their original units. The paired file counts lower, higher and tied
errors for the first method. There is no global average of unscaled
objective values.

## Reproduction

Use a fresh output directory and choose six CPUs on different cores.
Complete builds and tests before timing.

```sh
CC=gcc CXX=g++ cmake -S tests/pso -B build/swarm -G Ninja -DCMAKE_BUILD_TYPE=Release -DGAUL_BUILD_EXAMPLES=OFF
cmake --build build/swarm --target pso_study
ctest --test-dir build/swarm -R '^pso_' --output-on-failure
mkdir build/land
for i in 0 1 2 3 4 5; do
  taskset -c $((2*i)) python3 -B tests/pso/landscapes.py build/swarm/pso_study build/land "$i" &
done
wait
python3 -B tests/pso/landscape_report.py build/land --summary build/land
python3 -B tests/pso/landscape_report.py docs/pso/landscapes
```

The last command checks the [six worker archives](pso/landscapes/),
[summary](pso/landscapes/summary.csv) and [paired results](pso/landscapes/pairs.csv).
It verifies coverage, pairing, limits, solver accounting, first hits,
bounds and objective values. The C contract checks the new functions
at their optima and exercises a covariance with a tiny negative eigenvalue.
The smoke test also reruns the long Schwefel case that overflowed.
