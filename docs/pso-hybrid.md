# PSO neighbourhoods, stagnation and local refinement

Keep the selected global restart profile as the control. For longer
Rosenbrock runs, add coordinate refinement. Retain the plain variant
for short budgets and ordinary Rastrigin. The winning combination
depends on the objective, budget and success metric.

The [local solver comparison](pso-local.md) tests longer blocks of
coordinate refinement alongside GAUL Simplex and Hill Climbing.

## Results

Entries are counts reaching error ≤ 1e-6 out of 360 cases. Each pair
shows plain PSO first and the coordinate hybrid second. The last column
counts runs with at least one restart by 200k.

| Guide | Trigger | 20k | 100k | 200k | Flagged at 200k |
| --- | --- | ---: | ---: | ---: | ---: |
| Global | Collapse | 110 / 95 | 134 / 131 | 147 / 172 | 189 / 140 |
| Global | Slow | 113 / 103 | 131 / 128 | 146 / 168 | 253 / 230 |
| Global | Flat | 108 / 90 | 122 / 123 | 138 / 165 | 212 / 157 |
| Ring | Collapse | 120 / 119 | 122 / 120 | 122 / 128 | 0 / 0 |
| Ring | Slow | 120 / 119 | 128 / 121 | 138 / 135 | 218 / 188 |
| Ring | Flat | 120 / 119 | 125 / 120 | 132 / 131 | 116 / 120 |
| Grid | Collapse | 120 / 113 | 122 / 126 | 128 / 145 | 38 / 36 |
| Grid | Slow | 121 / 117 | 131 / 125 | 147 / 148 | 205 / 205 |
| Grid | Flat | 120 / 108 | 126 / 122 | 145 / 147 | 122 / 131 |

### Topology and trigger

At 20k the plain grid with slow progress led by one hit over several
alternatives. At 200k it tied the control on hits and achieved lower
error in 194 pairs, higher in 111 and equal in 55. On the rotated
ellipsoid at D = 20 the plain ring with collapse reduced median error
from the control's 48.17 to 12.73. No arm reached the ellipsoid or
shifted rotated Rastrigin target.

The collapse criterion never fired on the ring. Removing the spread
gate and using the slow criterion raised plain ring hits from 122 to
138 and plain grid hits from 128 to 147. On the global guide the same
change raised restart counts from 2,720 to 16,640 while hits fell from
147 to 146. On plain global Rosenbrock both alternative rules flagged
all 60 runs, up from 27, yet only one slow run and no flat run hit.
Earlier intervention alone did not reliably solve this problem.

### Local refinement

At 200k the global collapse hybrid won 177 strict error comparisons
against the control, lost 120 and tied 63. It gained 28 Rosenbrock hits
and lost three Rastrigin hits. On Rosenbrock the median error at D = 10
fell from 2.62 to 2.36e-8 (25/30 hits) and at D = 20 from 9.39 to
8.80e-6 (3/30 hits). The global slow hybrid had the highest Rosenbrock
hit count (33/60), but only 15 Rastrigin hits against 24 for the global
collapse hybrid. Even the best overall PSO hit count of 172 trails the
[earlier DE results](pso-boundaries.md) of 194 for rand and 206 for best.

### Check on separate seeds

The global collapse hybrid had the most hits at 200k and was compared
with the global collapse control on 240 cases using seeds 10–29.

| Calls | Control hits | Hybrid hits | Hybrid wins / losses / ties by error |
| --- | ---: | ---: | ---: |
| 20k | 72 | 63 | 85 / 152 / 3 |
| 100k | 90 | 85 | 101 / 137 / 2 |
| 200k | 99 | 111 | 104 / 95 / 41 |

At 200k the hybrid reached 17/40 Rosenbrock targets (15 at D = 10,
two at D = 20) against zero for the control. On Rastrigin it hit 14/40
against 19/40. The other four functions had equal hit counts. At 20k
the entire deficit came from Ackley at D = 20. This comparison checks
one selected challenger on additional seeds. It does not validate all
18 rankings or establish a universal crossover budget.

## Design

Use the [selected restart control](pso-diversity.md) with 20 particles,
inertia 0.7298, personal and social acceleration 2 and 1, speed limit 5
and full reflection. Repeat the six earlier functions at D = 10 and 20.
The 18 variants cross three guides, three restart criteria and two search
modes. All use the same initial positions and velocities per case.

### Neighbourhoods

Freeze all guides before moving any particle. The global control uses the
best point ever evaluated. For local topologies use the best personal
record among the particle itself and its neighbours. A ring connects
indices i−1 and i+1 modulo 20. A periodic grid has four rows of five,
with neighbours left, right, up and down. Ties prefer self, then the
listed order. Indices remain fixed across restarts.

### Restart criteria

Compare the best errors at the ends of consecutive blocks of 100 update
slots (2,000 evaluations), starting after initialisation. All criteria
require the current error to exceed 1e-6. At a signal replace the worst
quarter on the next swarm update while protecting the best record.
The first possible signal is after 2,020 evaluations.

| Trigger | Condition |
| --- | --- |
| collapse | Relative improvement ≤ 0.01% and normalised spread below 0.001 |
| slow | Relative improvement ≤ 1% at any spread |
| flat | No strict improvement in the block at any spread |

The slow rule changes both the progress threshold and the spread gate.
The flat rule tests exact stagnation in floating-point scores.

### Coordinate refinement

Each slot costs 20 evaluations. After the initial swarm, replace every
fifth update slot with ten pairs of coordinate probes around the best
point. Cycle through axes, testing both directions from the same centre,
clipping to the box and charging both calls even for duplicate points.
Carry the better point into the next pair, retaining the incumbent on
ties. Each axis starts at step 0.1. Multiply by 1.2 on success and halve on
failure, with bounds 1e-10 and 1. Steps persist across restarts. On a
strict improvement inject the point into the previous elite, update its
personal record and clear its velocity. No random draws occur in that
slot. Subsequent swarm updates consume the stream in swarm-update order.

At budgets of 20k, 100k and 200k the hybrid spends 3,980, 19,980 and
39,980 evaluations respectively on refinement. The trigger window then
includes 80 swarm updates and 20 refinement slots. Local gains count
successful pairs. Repair counts refer to swarm coordinates only.
The comparison measures objective calls, not elapsed time.

## Reproduction

Build the [standalone target](pso.md). Run from the repository root with
a fresh output directory. Set the worker count to match the host.

```sh
python3 -B tests/pso/hybrid.py build/swarm/pso_study build/hybrid --jobs 10
python3 -B tests/pso/hybrid_report.py build/hybrid --summary build/hybrid/summary.csv
python3 -B tests/pso/hybrid.py build/swarm/pso_study build/hybrid --jobs 10 --holdout
python3 -B tests/pso/hybrid_report.py build/hybrid
python3 -B tests/pso/hybrid_report.py docs/pso/hybrid
```

The [screen](pso/hybrid/runs.csv.gz) uses seeds 30–59. Select the variant
with the most hits at 200k, breaking ties in grid order. If the control
wins, take the best challenger. The [holdout](pso/hybrid/holdout.csv.gz)
uses seeds 10–29, disjoint from this screen. The same functions and
dimensions recur, so this tests sensitivity to seeds only. Each run
contributes three nested checkpoints. GCC Release on WSL2 ran ten
independent workers.

The final command checks the archives without running the solvers.
It verifies coverage, objective values, bounds, first hits, restart
windows, evaluation accounting and the [summary](pso/hybrid/summary.csv).
The 1,080 control checkpoints must reproduce the archived restart arm.
For a given topology and search, if slow has never triggered, neither
alternative can have triggered and all recorded outcomes must match.

Each summary row covers 30 seeds. Wins and losses compare strict errors
with the previous control (base), or change just one factor to global,
collapse or plain PSO. Ties are the remaining cases. Flagged counts runs
with at least one restart and resets counts all restart events.
