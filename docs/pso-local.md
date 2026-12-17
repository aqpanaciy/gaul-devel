# Equal-cost local search in PSO

Simplex with 2,000-call blocks produced the most hits among the six
configurations at 100k and 200k. Its advantage came mainly from
10-dimensional Rosenbrock. Keep the earlier frequent coordinate updates
as a reference and test longer Simplex blocks for specific low-dimensional
tasks. There is little evidence for changing the general default.

The [follow-up study](pso-allocation.md) compares six block sizes
in four dimensions and tests adaptive allocation on separate seeds.
The [switching study](pso-switching.md) keeps the allocation fixed
and chooses the local solver after each block.

## Results

Each cell counts runs reaching error ≤ 1e-6 out of 600. The last column
counts first target crossings during local search at the final budget.

| Block | Local method | 20k | 100k | 200k | First hit in local search |
| ---: | --- | ---: | ---: | ---: | ---: |
| 400 | Coordinate | 187 | 210 | 247 | 179 |
| 400 | Simplex | 185 | 209 | 237 | 1 |
| 400 | Hill | 192 | 212 | 249 | 209 |
| 2,000 | Coordinate | 186 | 213 | 242 | 56 |
| 2,000 | Simplex | 186 | 258 | 285 | 56 |
| 2,000 | Hill | 189 | 215 | 241 | 58 |

With 400-call blocks Hill led by only two hits over coordinate search
at 200k. It won 256 strict error comparisons, lost 224 and tied 120.
Simplex won 204 and lost 286 against the same control. Increasing the
block length changed the ordering. At 2,000 calls Simplex won 248 and
lost 220 against coordinate search, and won 253 and lost 216 against
Hill. A solution can first cross the target during a swarm update even
when earlier local work helped. The last column does not measure causality.

### Sensitivity to dimension and block length

The following pairs give hits at D = 10 / D = 20 out of 50 per dimension
after 200k calls. Every method reached all Sphere and Ackley targets.
None reached the rotated ellipsoid or shifted rotated Rastrigin target.

| Block | Local method | Rosenbrock | Rastrigin | Median Rosenbrock error at D = 20 |
| ---: | --- | ---: | ---: | ---: |
| 400 | Coordinate | 5 / 1 | 41 / 0 | 0.0174 |
| 400 | Simplex | 1 / 0 | 36 / 0 | 0.267 |
| 400 | Hill | 8 / 1 | 39 / 1 | 0.0392 |
| 2,000 | Coordinate | 3 / 0 | 39 / 0 | 0.178 |
| 2,000 | Simplex | 45 / 0 | 40 / 0 | 6.84 |
| 2,000 | Hill | 4 / 0 | 37 / 0 | 0.0651 |

At D = 10 the longer Simplex blocks gave median Rosenbrock error
3.72e-13 against 4.78e-4 for coordinate and 3.66e-4 for Hill. At D = 20
the order reversed for Simplex. On the rotated ellipsoid the same
Simplex configuration had medians 0.307 and 64.8 at D = 10 and 20.
Longer blocks also mean fewer interactions with PSO and fewer simplex
initialisations. The experiment cannot separate these effects.

Across 600 runs at 200k the adapter rejected 556,522 extra requests
for 400-call Simplex blocks and 72,985 for 2,000-call blocks. Neither
count contributes to the 24 million local evaluations per configuration.
Runtime overhead and alternative starting radii were not studied.

### Earlier schedule

For context, the [earlier coordinate search](pso-hybrid.md) on the same
600 cases reached 158, 216 and 283 targets at the same total budgets
when pooling the screen and holdout. At 200k it reached 40/50 and 5/50
Rosenbrock targets in 10 and 20 dimensions. It used 39,980 local calls
and tested collapse every 100 mixed slots. The new runs use 40,000 local
calls and test collapse every 100 swarm sweeps. The difference between
285 and 283 hits is descriptive and cannot isolate a solver effect.

## Design

Keep the [selected hybrid](pso-hybrid.md) with 20 particles, fixed
inertia 0.7298, accelerations 2 and 1, speed limit 5, global guidance,
full reflection and a partial restart on collapse. Use the same six
functions at D = 10 and 20 and seeds 10–59 for every method. Each
configuration has 600 runs. Seeds and functions come from earlier
experiments. There is no independent tuning or validation set here.

The original 20-call coordinate slot would not even cover the 21 initial
vertices of a 20-dimensional simplex. Instead each cycle uses four parts
swarm work and one part refinement. Compare two block lengths.

| Local calls per block | Swarm calls per cycle | Blocks by 20k / 100k / 200k |
| ---: | ---: | ---: |
| 400 | 1,600 | 10 / 50 / 100 |
| 2,000 | 8,000 | 2 / 10 / 20 |

The first swarm allocation includes initialisation. All three solvers
receive exactly 4,000, 20,000 and 40,000 local calls at the three nested
checkpoints. The 3,600 runs consume 720 million search evaluations.
The final consistency check recomputes the stored best after each run
outside the search budget. Every comparison uses equal objective work,
not elapsed time. The earlier 20-call schedule remains available but
has a different cadence and is excluded from paired comparisons.

Evaluate the collapse criterion every 100 actual swarm sweeps. Include
improvements from intervening local calls in the progress calculation.
Swarm updates use the same MT19937 draw schedule. All local candidates
are clipped to the box. Repeated points still cost calls. Track the best
point seen by the objective callback throughout a block. On a strict
improvement replace the previous elite's position and personal record,
clear its velocity and retain the new global best.

### Solvers

* **Coordinate** uses the earlier cyclic pair of probes from a common
  centre. Each axis starts at 0.1. On success multiply its step by 1.2,
  otherwise halve it. Steps persist across blocks in [1e-10, 1].
* **Simplex** calls GAUL [ga_simplex_double](../src/ga_simplex.c) with a
  fresh simplex around the incumbent in every block. The built-in GAUL
  RNG is seeded once per run. Start at radius 0.1 and halve the next
  block's initial radius after a block without improvement, down to
  1e-10. GAUL controls restarts and coefficients inside the block.
  Charge all initial vertices including the incumbent. An iteration can
  request more points than the remaining budget. The adapter rejects
  those requests before calling the objective, assigns worst fitness
  and stops at the next iteration hook. Only completed scores can enter
  the swarm. Skipped requests are counted separately.
* **Hill** calls GAUL [ga_next_ascent_hillclimbing](../src/ga_climbing.c)
  from the already scored incumbent. GAUL cycles through alleles and
  accepts strict improvements. The study supplies the required mutation
  callback. Each axis starts positive with step 0.1. A success keeps
  direction and grows the step by 1.2. A failure reverses direction.
  Two consecutive failures on that axis halve the step and clear its
  failure count. State persists across blocks with the same step bounds
  as coordinate search. Results apply to this mutation rule.

Each GAUL invocation uses a temporary population. The iteration hook
has no userdata argument, so the adapter supports one active local
solver per sequential process. Independent processes can run in parallel.
The public library and its stopping rules are unchanged.

## Reproduction

Build the [standalone study](pso.md). The archive was generated with
GCC Release on WSL2. Adjust worker count as needed. Run from the
repository root using a fresh output directory.

```sh
python3 -B tests/pso/local_search.py build/swarm/pso_study build/local --jobs 10
python3 -B tests/pso/local_report.py build/local --summary build/local/summary.csv
python3 -B tests/pso/local_report.py docs/pso/local
```

The last command checks the [archive](pso/local/runs.csv.gz) and rebuilds
the [summary](pso/local/summary.csv) in memory. It checks case coverage,
initial scores, best points, budgets, first-hit phases and restart windows.
Each summary row covers 50 seeds. Wins and losses compare strict errors
at the same block length. Remaining cases are ties. Local hits count first
target crossings during refinement. Improved blocks count strict gains
over the entering incumbent. Raw gains count successful pairs for
coordinate search and individual record-breaking calls for GAUL.
