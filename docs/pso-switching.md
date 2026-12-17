# Adaptive switching between Simplex and Hill Climbing

For 2,000-call blocks, feedback starting with Hill gave the best mean
error rank at 200k. Alternation starting with Simplex reached the most
targets. Keep both controls. These cases do not establish that the extra
complexity of feedback is worthwhile when target attainment is the goal.
The [joint study](pso-joint.md) tests feedback with a variable local
budget and a live Simplex solver across Hill Climbing blocks.

## Results

Hits count errors at most 1e-6 out of 360 cases. Ranks at 200k compare
the six policies within each block size. The capped rank treats all hits
as tied. S and H denote the first solver, Simplex and Hill respectively.

| Block | Policy | 20k | 100k | 200k | Rank | Capped rank |
| ---: | --- | ---: | ---: | ---: | ---: | ---: |
| 400 | Simplex | 84 | 121 | 136 | 3.729 | 3.818 |
| 400 | Hill | 95 | 121 | 140 | 3.624 | 3.332 |
| 400 | Alternate S | 95 | 118 | 139 | 3.481 | 3.562 |
| 400 | Alternate H | 93 | 125 | 138 | 3.471 | 3.560 |
| 400 | Feedback S | 96 | 121 | 134 | 3.294 | 3.315 |
| 400 | Feedback H | 93 | 119 | 138 | 3.401 | 3.413 |
| 2,000 | Simplex | 72 | 121 | 147 | 4.161 | 3.878 |
| 2,000 | Hill | 95 | 119 | 138 | 3.343 | 3.462 |
| 2,000 | Alternate S | 96 | 134 | 157 | 3.560 | 3.571 |
| 2,000 | Alternate H | 94 | 136 | 154 | 3.538 | 3.576 |
| 2,000 | Feedback S | 96 | 131 | 152 | 3.222 | 3.324 |
| 2,000 | Feedback H | 94 | 131 | 153 | 3.176 | 3.189 |

### Does feedback add value beyond alternating?

Compare each feedback run with alternation starting with the same solver.
At 200k, wins and losses count lower and higher errors respectively.
The last column counts new and missed target hits in that comparison.

| Block | First | Wins | Losses | Ties | New / missed hits |
| ---: | --- | ---: | ---: | ---: | ---: |
| 400 | Simplex | 156 | 145 | 59 | 1 / 6 |
| 400 | Hill | 165 | 143 | 52 | 4 / 4 |
| 2,000 | Simplex | 163 | 98 | 99 | 0 / 5 |
| 2,000 | Hill | 154 | 87 | 119 | 1 / 2 |

For 2,000-call blocks, every difference in paired target attainment
between feedback and alternation came from ordinary Rastrigin.
Alternation starting with Simplex reached 19/60 Rastrigin targets,
against 14/60 for feedback starting with Simplex. On Rosenbrock each
feedback order beat its alternating counterpart in 48/60 pairs and
lost 12. All four mixed policies hit 18/60 Rosenbrock targets.
No configuration reached the rotated ellipsoid or shifted rotated
Rastrigin target. These failures limit the scope of any recommendation.

### Sensitivity to the first block

Before reaching the target, feedback starting with Simplex assigned
41.4% of 400-call blocks and 56.1% of 2,000-call blocks to Simplex.
Starting with Hill reduced those shares to 35.1% and 34.4%.
The solver score can become stale while the other method runs.
The forced trial limits this effect but does not remove order dependence.
The two starting orders and the three checkpoints share the same cases.

## Design

Keep the [selected PSO profile](pso-local.md), full reflection, global
guide, fixed inertia and a partial restart on collapse. Use 20 particles
and a fixed 20% local search share. Test Sphere, Rosenbrock, Rastrigin,
Ackley, the rotated ellipsoid and shifted rotated Rastrigin at D = 10,
20 and 40 with seeds 60–79. There are 360 matched cases per configuration.

Each cycle uses four swarm blocks followed by one local block. Swarm
initialisation counts against the first allocation. The two block sizes
give different opportunities for adaptation.

| Block | Local calls at 20k / 100k / 200k | Local blocks at the same checkpoints |
| ---: | --- | --- |
| 400 | 4,000 / 20,000 / 40,000 | 10 / 50 / 100 |
| 2,000 | 4,000 / 20,000 / 40,000 | 2 / 10 / 20 |

The total is 4,320 runs and 864 million objective calls. The three
checkpoints are nested. Each run uses the same objective budget.
No elapsed-time comparison or extra evaluation for selection is included.

### Local solvers

Both solvers start at the swarm's current best and return strict
improvements through the same elite update. Use ga_simplex_double with
a fresh simplex on every invocation, matching the earlier fixed control.
Its starting radius persists and halves after an unsuccessful Simplex
block. The [continuation mechanism](pso-continuation.md) is outside this
comparison. Use ga_next_ascent_hillclimbing with the same adaptive
single-axis mutation as in the local solver study. Hill directions,
step lengths and failure counts persist between Hill blocks. Simplex
uses GAUL's seeded RNG and the swarm uses an independent MT19937 stream.
No selection rule draws random numbers.

### Selection rules

Compare Simplex alone, Hill alone, strict alternation and feedback.
Run both mixed strategies twice per case, once starting with each method.
Suffixes -s and -h indicate the first solver. These orders reuse seeds
and are reported separately.

1. Try each solver once. All blocks cost the same within a run.
2. Measure the relative drop in best error during the local block only.
   Use (before − after) / before, or zero when before is zero.
3. Initialise each method's score with its first reward. Thereafter
   average its old score and new reward with equal weights. The unused
   method retains its previous score.
4. Choose the higher score. Switch on a tie within 1e-12 and always
   try the other method after four consecutive uses.

Alternation ignores rewards. At block size 2,000 the first two blocks
consume the entire 20k checkpoint's local budget. The two mixed rules
must agree there given the same first solver. Feedback continues after
the 1e-6 target is met. Its score reflects recent progress, which can
depend on the point supplied by the swarm and the preceding solver.

## Reproduction

Build the [standalone target](pso.md). From the repository root choose
a fresh directory. The archive used GCC Release on WSL2. Adjust worker
count as needed.

```sh
python3 -B tests/pso/switching.py build/swarm/pso_study build/switch --jobs 10
python3 -B tests/pso/switching_report.py build/switch --summary build/switch/summary.csv
python3 -B tests/pso/switching_report.py docs/pso/switching
```

The last command checks the [archived runs](pso/switching/runs.csv.gz)
and recomputes the [summary](pso/switching/summary.csv) in memory. Trace
entries give the solver and errors before and after each local block
since the last checkpoint. The verifier reconstructs the complete
sequence from these increments, checks objective values, first hits,
budget accounting and equal starts, and compares all 720 final Simplex
controls with the previous allocation archive.

Each summary row covers 20 seeds. Ranks compare the six alternatives
at a given block size, dimension, function, seed and checkpoint. Lower
error ranks first with average ranks for ties. Wins and losses use
strict errors and compare mixed strategies with alternation in the
same starting order. Switch counts measure changes between consecutive
local calls to solvers, excluding the initial choice. The before_hit
columns count decisions made before reaching the target, including
the local block that first hits it. New and missed hits are paired
gains and losses of target attainment against the named control. These reused
benchmark cases support descriptive comparisons only.
