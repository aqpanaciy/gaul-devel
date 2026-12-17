# PSO stagnation, adaptive inertia and diversity recovery

For long searches on these functions, try the selected profile with
fixed inertia, reflection and a partial restart. Keep the unmodified
profiles for replay. The particular feedback rule tested here slowed
early convergence and did not add target hits to the best restart arm.

The [follow-up experiment](pso-hybrid.md) retains the selected restart
arm as its control and tests topology, stagnation and local refinement.

## Results on the six earlier functions

Each entry counts hits out of 360 cases at error ≤ 1e-6. The last three
columns compare error with the corresponding fixed profile at 200k.

| Profile | Mode | 20k | 100k | 200k | Wins | Losses | Ties |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| original | fixed | 118 | 118 | 118 | — | — | — |
| original | adaptive | 30 | 90 | 97 | 111 | 248 | 1 |
| original | restart | 118 | 122 | 134 | 96 | 4 | 260 |
| original | both | 30 | 91 | 118 | 118 | 241 | 1 |
| selected | fixed | 107 | 107 | 107 | — | — | — |
| selected | adaptive | 42 | 98 | 123 | 175 | 184 | 1 |
| selected | restart | 110 | 134 | 147 | 178 | 3 | 179 |
| selected | both | 42 | 105 | 145 | 183 | 176 | 1 |

### Did the swarm recover?

The table follows runs with a first signal by 200k. Each row counts
runs once, even when the intervention repeats. The spread column
counts recovery in the next sweep. The last two columns measure later
progress relative to the first signal, through the final checkpoint.

| Profile | Mode | Flagged | Spread recovered | Error down ≥1% | Target reached |
| --- | --- | ---: | ---: | ---: | ---: |
| original | fixed | 127 | 3 | 7 | 0 |
| original | restart | 127 | 127 | 95 | 16 |
| selected | fixed | 189 | 10 | 37 | 0 |
| selected | restart | 189 | 189 | 174 | 40 |
| original | adaptive | 95 | 38 | 29 | 4 |
| original | both | 95 | 95 | 57 | 25 |
| selected | adaptive | 98 | 35 | 58 | 29 |
| selected | both | 98 | 98 | 79 | 51 |

None of the 316 flagged fixed runs reached the target on their own.
Even among the 139 already flagged by 20k, none hit by 200k without
intervention, while 41 matched restart runs did. This supports the
diagnosis of premature convergence for a subset of the failures.
It does not prove convergence to a local minimum. For example, original
fixed missed all 60 Rosenbrock targets without triggering once.

Restarting repeatedly cost 2,378 replacement sweeps for original and
2,720 for selected, all within budget. The added hits came exclusively
from ordinary Rastrigin (+14 original, +27 selected) and Ackley (+2 and
+13). On Rastrigin the selected restart arm hit 25/30 at D = 10 and
2/30 at D = 20. On shifted rotated Rastrigin at D = 20 it reduced
median error from 34.82 to 20.89. No arm reached the target on that
function, Rosenbrock or the rotated ellipsoid. For comparison, the
[earlier DE runs](pso-boundaries.md) hit 194 (rand) and 206 (best)
of the same 360 cases at 200k.

Adaptive inertia changed the set of runs that triggered. No adaptive
run on the six functions triggered by 20k. The combined arm therefore
matched adaptive alone at that checkpoint. By 200k the combined arm
gained 21 hits over adaptive alone for original and 22 for selected.
The gap of two hits between selected restart and selected both is too
small to establish a general advantage. These results concern one
feedback rule, one trigger and one restart fraction.

### Boundary probes

At 200k all eight arms hit every nearbox target. On face, selected
fixed reached 58/60 and selected restart recovered the other two.
All remaining arms reached 60/60. These cases are separate from the
six-function totals above.

## Experimental design

Freeze both [PSO profiles](pso-boundaries.md), use full reflection in
every arm and repeat seeds 30–59 at D = 10 and 20. Use the same six
functions and two separate boundary probes as the previous study.
The four arms form a two-by-two comparison.

| Mode | Inertia | Response to a stagnation signal |
| --- | --- | --- |
| fixed | 0.7298 | observe only |
| adaptive | spread feedback | observe only |
| restart | 0.7298 | replace the worst quarter |
| both | spread feedback | replace the worst quarter |

Spread S is the root mean square deviation of current coordinates from
their per-axis centroid, divided by the box width 10. Average over all
particles and axes before taking the square root. This measures positions,
not velocities or the distribution of personal records.

For adaptive inertia, start after initialisation and update every ten
complete sweeps. Use w = 0.86 − 0.24 min(S / 0.1, 1). A wide swarm gets
0.62 and a collapsed swarm gets 0.86. Higher inertia can prolong movement
but cannot revive zero velocity when both attraction terms vanish.

At the end of each non-overlapping 100-sweep window flag possible
premature convergence when all three conditions hold.

* The best error remains above the known 1e-6 target.
* The relative improvement since the start of the window is at most 1e-4.
* S is below 0.001, equivalent to an RMS deviation below 0.01.

A window costs 4,000 calls for original and 2,000 for selected, excluding
initialisation. The test can miss a swarm that retains scattered outliers
or makes very slow progress. The gate uses a known target and would need
a user-supplied stopping criterion for an unknown objective.

At each signal in a restart arm protect the first particle with the
lowest personal error. Select the worst quarter by personal error with
ties in index order. On the next sweep replace their positions uniformly
in the box and velocities uniformly in [-2,2), discard their personal
records and initialise new records from their evaluations. Preserve the
global best. Reuse the two uniform draws per axis and the normal evaluation
slot. Other particles keep their scheduled draws. All runs continue after
hitting the target but cannot trigger a new restart after a hit.

The 3,840 runs cost 768 million objective evaluations. Each run contributes
three nested checkpoints at 20k, 100k and 200k, including initialisation.
GCC Release on WSL2 ran eight independent processes concurrently. These
are equal-work measurements. The seeds and functions are reused, so
the results do not estimate generalisation to unseen families.

## Public partial restart verification

The installed C test `pso_restart` checks the [API contract](pso-api.md)
for both optimization directions. It probes the inclusive progress limit
and the strict normalized RMS limit below, at and above their thresholds.
It checks successive 100-sweep windows, personal record selection, ties,
the frozen guide, replacement draws with both generators and stopping
between replacements.

The study test `pso_api_diversity` compares six runs with the local
prototype. The full GCC Release replay uses the archived restart arm
with fixed inertia, Reflect, MT19937 and a target of 1e-6. It covers
eight functions in 10D and 20D, seeds 30 through 59 and both profiles.

| Profile | Runs | Partial restarts | Target hits |
| --- | ---: | ---: | ---: |
| Classic | 480 | 2,378 | 254 |
| Selected | 480 | 2,722 | 267 |
| Total | 960 | 5,100 | 521 |

The API evaluated 37,390 replacement particles. All 2,880 checkpoints
at 20,000, 100,000 and 200,000 evaluations agreed on the initial score,
first hit and restart count. At the 1,396 checkpoints before a hit,
the best score and coordinates matched exactly. The prototype continues
after a hit with restarts suppressed. The API stops at the hit, so the
remaining checks verify the evaluation count, target and persistence of
the terminal result across repeated calls.

Run from the source root in a fresh build directory.

```sh
CC=gcc CXX=g++ cmake -S tests/pso -B build/diversity-api -G Ninja -DCMAKE_BUILD_TYPE=Release -DGAUL_BUILD_EXAMPLES=OFF
cmake --build build/diversity-api --target pso_study
ctest --test-dir build/diversity-api -R '^pso_api_diversity$' --output-on-failure
python3 -B tests/pso/api_diversity.py build/diversity-api/pso_study --archive docs/pso/diversity/runs.csv.gz --jobs 6
```

## Reproduction

Build the [standalone study](pso.md). From the repository root choose
a fresh output directory and adjust the worker count as needed.

```sh
python3 -B tests/pso/diversity.py build/swarm/pso_study build/diversity --jobs 8
python3 -B tests/pso/diversity_report.py build/diversity --summary build/diversity/summary.csv
python3 -B tests/pso/diversity_report.py docs/pso/diversity
```

The last command checks the [archive](pso/diversity/runs.csv.gz) and
regenerates the [summary](pso/diversity/summary.csv) in memory. All 2,880
fixed checkpoints must match the earlier reflection runs in starting score,
error, first hit, repair count and best coordinates. Each restart arm must
agree with its control on the time, error and spread of the first signal.
Without a signal all recorded fields must agree. These checks complement
objective rescoring and validation of budgets, bounds and first hits.

Each summary row covers 30 seeds. Wins and losses use strict final errors
against fixed at the indicated checkpoint. Flagged counts runs with at
least one signal and resets counts all partial restarts. Spread_restored
counts flagged runs with S ≥ 0.001 one sweep after the first signal.
Improved counts runs with at least a 1% reduction in best error since
that signal. Hits_after_event counts subsequent target hits. These
measures separate immediate dispersion, progress and target attainment.
