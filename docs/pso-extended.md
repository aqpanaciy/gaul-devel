# PSO parameter sensitivity and time budgets

The selected swarm often found a better point early. DE/best won more
pairs at 20 ms and at 20,000 evaluations. Keep both PSO profiles in the
[standalone study](pso.md). The screen optimised final rank, and switching
the default would lose target hits at a fixed evaluation budget.

The [follow-up study](pso-boundaries.md) freezes both configurations
and compares boundary policies at up to ten times the evaluation budget.

## Parameter screen

For each of six functions at D = 10 and each seed 0–9, run all 60
combinations for 20,000 evaluations including initialisation. Rank their
minimum observed errors from 1 (lowest) to 60 with average ranks for ties.
Select by mean rank across the 60 cases, breaking ties in grid order.
The following marginal means average over all other settings.

| Factor | Levels | Mean ranks in the same order |
| --- | --- | --- |
| Particles | 20, 40, 80 | 28.43, 29.10, 33.97 |
| Personal and social acceleration | (1,1), (1.49618,1.49618), (2,2), (2,1), (1,2) | 31.19, 25.12, 45.34, 21.34, 29.51 |
| Component speed limit | 0.5, 2, 5, unlimited | 28.54, 28.46, 31.25, 33.75 |

Acceleration showed the largest spread. The effect of clipping depended on
the other parameters. At 20 particles and (2,1), the same four limits
scored 20.80, 17.66, **14.75** and 19.14. This selected configuration 14
over the original configuration 25 (40 particles, symmetric 1.49618,
limit 2, rank 22.85). Zero encodes unlimited speed in the files.

Inertia stays at 0.7298. Each component starts with velocity uniform in
[-2,2) for every profile. Clip from the first update, clamp positions
to [-5,5] and reset velocity on overshoot. Freeze the global best during
each sweep. Smaller swarms get more sweeps under the same budget.
MT19937 generates positions first, so equal sizes share starting points
and different sizes share a prefix. Changing size also changes the stream
offset for velocities. GAUL DE uses its own seeded built-in generator
after the shared positions. Both DE strategies use 40 individuals,
one difference vector, exponential crossover, F = 0.5 and CR = 0.8.
Only PSO received a parameter search.

## Held-out comparison

Use seeds 30–59 at D = 10 and 20 on the same six functions. Each of the
360 cases has four results per budget. The screen did not see D = 20
or these seeds. The functions were reused, so transfer to other problems
remains untested. All minima are zero. A hit means error at most 1e-6.

| Budget | Original PSO rank / hits | Selected PSO | DE/rand | DE/best |
| --- | ---: | ---: | ---: | ---: |
| 1 ms | 1.811 / 0 | 1.444 / 0 | 3.903 / 0 | 2.842 / 0 |
| 5 ms | 2.419 / 30 | 1.611 / 72 | 3.894 / 1 | 2.075 / 32 |
| 20 ms | 2.669 / 90 | 2.304 / 103 | 3.222 / 119 | 1.804 / 135 |
| 20,000 evaluations | 2.685 / 119 | 2.431 / 103 | 3.186 / 120 | 1.699 / 127 |

Strict wins by selected PSO count any lower error, even below target.

| Budget | vs original | vs DE/rand | vs DE/best | Median evaluations, original / selected / rand / best |
| --- | ---: | ---: | ---: | --- |
| 1 ms | 238 | 356 | 326 | 961.5 / 974 / 932.5 / 986 |
| 5 ms | 260 | 347 | 253 | 5134.5 / 5194.5 / 5199.5 / 5618 |
| 20 ms | 219 | 231 | 160 | 21554.5 / 21155 / 21953.5 / 24115.5 |
| 20,000 evaluations | 217 | 222 | 125 | 20000 for all |

The only tie involving selected PSO was against original PSO at fixed
work. The selected profile lost three Sphere and thirteen Ackley hits
relative to the original at fixed work. Its early lead against DE/best
persisted across timed passes. Strict wins in individual passes were
323/327/325 at 1 ms, 250/253/253 at 5 ms and 159/162/160 at 20 ms.

| Selected PSO wins against DE/best out of 60 | 1 ms | 5 ms | 20 ms | 20,000 evaluations |
| --- | ---: | ---: | ---: | ---: |
| Sphere | 60 | 53 | 44 | 30 |
| Rosenbrock | 53 | 24 | 5 | 7 |
| Rastrigin | 55 | 37 | 0 | 0 |
| Ackley | 60 | 48 | 45 | 21 |
| Rotated ellipsoid | 49 | 37 | 25 | 26 |
| Shifted rotated Rastrigin | 49 | 54 | 41 | 41 |

At 20 ms DE/rand reached the Rastrigin target 29 times, DE/best twice
and neither swarm once. On shifted rotated Rastrigin the selected swarm
won 13/30 against DE/best at D = 10 and 28/30 at D = 20. No method
hit the target on that function or the rotated ellipsoid. These results
depend on the landscape, dimension and definition of success.

## Objectives and clocks

Use the original Sphere and Rosenbrock and add the following functions
on the same box. Rastrigin sums x² + 10(1 − cos(2πx)). Ackley uses
−20 expm1(−0.2 sqrt(mean(x²))) − e expm1(mean(cos(2πx)) − 1).
For rotation subtract twice the coordinate mean from every coordinate,
then negate the first coordinate. This is one fixed orthogonal rotation.
The ellipsoid sums 10^(6i/(D−1)) times the squared rotated coordinate
for zero-based i. For shifted Rastrigin subtract the alternating vector
(+1.25, −1.25, …) before rotation. The minimisers are zero except for
Rosenbrock (ones) and shifted Rastrigin (the shift vector).

GCC 15.2 Release, WSL2, Xeon X5675, logical CPU 2. Launch one process
per run sequentially. Rotate method order by seed and pass. Warm up each
function and dimension with seed 29 for every method before each timed
block. Start the monotonic clock before RNG and population setup, after
process startup and objective preparation. Read it after every evaluation.
Each run supplies three nested prefixes. Keep only scores completed by
each deadline, including partially evaluated generations. Finishing the
last sweep or generation and cleanup can increase elapsed_us beyond
20,000 µs. The deadlines measure solution availability, not return latency.
The clock overhead is included for both solvers. Scheduling, machine
speed and the relative cost of the objective can change the crossover.

Take the row with the median evaluation count of three passes separately
for each case, method and deadline. All 12,960 snapshots had a point.
The three passes reuse seeds to assess timing variability. They do not
increase the independent seed count. The fixed series has 1,440 runs.
Treat all comparisons as descriptive.

## Reproduction

Build the [standalone target](pso.md) and choose a fresh output directory.
Use an available logical CPU in place of 2 if necessary.

```sh
taskset -c 2 python3 -B tests/pso/extended.py build/swarm/pso_study build/grid
taskset -c 2 python3 -B tests/pso/extended.py build/swarm/pso_study build/grid --holdout
python3 -B tests/pso/extended_report.py build/grid --summary build/grid/summary.csv
python3 -B tests/pso/extended_report.py docs/pso/extended
```

The last command checks the archived data without running the solvers.
It recomputes objective values from saved points, checks budget coverage,
starting scores, first hits and consistency of fixed and timed prefixes,
and rebuilds the [ranks](pso/extended/ranks.csv) and
[summary](pso/extended/summary.csv). In the summary ms = 0 denotes fixed
work. The compressed CSV files contain the [screen](pso/extended/screen.csv.gz),
[fixed runs](pso/extended/fixed.csv.gz) and [time slices](pso/extended/timed.csv.gz).
The config column indexes the grid. For DE it identifies population size
only. Method de is DE/rand and best is DE/best.
