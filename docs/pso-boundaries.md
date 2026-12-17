# Boundary handling and longer PSO runs

Keep both profiles and the existing default for reproducibility. Prefer
full reflection for a new experiment with optima close to a box boundary.
The six earlier problems show no consistent gain from a policy change.
For long runs on those problems, include both DE strategies.

The [diversity experiment](pso-diversity.md) uses full reflection
throughout to isolate the effects of inertia and partial restarts.

## Results

Counts below are hits out of 360 on the six earlier functions and out of
60 per boundary probe. The probe columns show 200,000 calls. The only
change on either probe after 20,000 calls was one extra hit for selected
damp on face at 100,000 calls.

| Profile | Policy | 20k | 100k | 200k | Nearbox | Face |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| original | stop | 119 | 120 | 120 | 0 | 60 |
| original | keep | 119 | 119 | 120 | 0 | 58 |
| original | reflect | 118 | 118 | 118 | 60 | 60 |
| original | damp | 119 | 119 | 119 | 60 | 60 |
| selected | stop | 103 | 104 | 104 | 0 | 59 |
| selected | keep | 99 | 100 | 100 | 0 | 55 |
| selected | reflect | 107 | 107 | 107 | 60 | 58 |
| selected | damp | 104 | 104 | 104 | 58 | 54 |
| DE/rand | clip | 120 | 188 | 194 | 59 | 60 |
| DE/best | clip | 127 | 202 | 206 | 35 | 60 |

### Why clipping failed near the boundary

At 200k, every best point on nearbox from stop or keep had at least
one coordinate exactly on a bound. One such coordinate costs at least
0.05² = 0.0025, already 2,500 times the target. For original stop the
median number of these coordinates over 60 cases was eight and the
median error was 0.020. For selected stop the medians were six and
0.015. Both medians were unchanged from 20k. With full reflection
neither profile had a best point on a bound and both hit all 60 targets
by 20k. On face, exact boundary coordinates are desirable and the
original stop rule succeeded in all 60 cases.

If a particle sits at a bound with zero velocity and both its personal
and global best share that coordinate, all three velocity terms vanish
until the guide changes. Clipping can create this state. Mirroring
overshoot preserves an interior displacement. The recorded points
establish the boundary error, but do not trace individual particles.

### What additional evaluations bought

On the earlier six functions, original stop reduced its error after
20k in 350 of 360 cases and selected stop in 336. Each gained just one
target hit. At 200k original stop reached all 60 Sphere and all 60 Ackley
targets and none on the other four functions. Against original stop,
full reflection gave 188 lower errors, 166 higher and six ties. For
selected the corresponding counts were 158, 140 and 62. These small
differences do not establish a universal policy.

At 200k DE/best beat original stop in 331 pairs and lost 28 with one
tie. It hit 50 of 60 Rosenbrock targets and 24 rotated ellipsoid targets.
DE/rand hit all 60 ordinary Rastrigin targets against 14 for DE/best.
Only DE/rand hit shifted rotated Rastrigin (three times). Even the most
successful method here still missed many targets.

## Design

Keep the two [previous profiles](pso-extended.md) fixed in
[boundaries.py](../tests/pso/boundaries.py). The study script uses them
directly without reranking the screen. The original CLI keeps its defaults.

| Profile | Particles | Personal | Social | Speed limit |
| --- | ---: | ---: | ---: | ---: |
| original | 40 | 1.49618 | 1.49618 | 2 |
| selected | 20 | 2 | 1 | 5 |

Use inertia 0.7298, initial velocity components in [-2,2), the same
random draws for each policy within a profile and a fixed global best
during each sweep. Apply the velocity cap first. Change only coordinates
that would cross the box [-5,5]. Landing exactly on a bound is allowed.

| Policy | New position after overshoot | New velocity |
| --- | --- | --- |
| stop (original rule) | nearest bound | 0 |
| keep | nearest bound | unchanged |
| reflect | mirror the overshoot inside the box | reverse |
| damp | mirror the full overshoot inside the box | reverse and halve |

One reflection suffices because the largest step is 5. Neither reflection
uses additional random draws. DE/rand and DE/best retain the earlier
40-member configuration and clamp coordinates. Their stop label denotes
clipping only. DE has no velocity. Count each repaired coordinate once.

Use seeds 30–59 at D = 10 and 20. Repeat the six earlier functions and
report two new Sphere variants separately. For nearbox, the minimiser
alternates +4.95 and −4.95. For face, the first D/2 coordinates alternate
+5 and −5 and the rest are zero. Both objectives sum squared distances
to their minimisers. They isolate boundary behaviour on smooth separable
landscapes and give no evidence about general constrained problems.

Each of the 4,800 trajectories runs to 200,000 objective calls including
initialisation. Save best points, errors, cumulative coordinate repairs
and first hits at 20,000, 100,000 and 200,000 calls. The three checkpoints
share one trajectory. Each run continues after reaching error ≤ 1e-6.
Runs use separate processes on WSL2 with GCC Release. Concurrent workers
are suitable for evaluation budgets. No wall-clock comparison is made here.

## Public API replay

The [library](pso-api.md) supports four combinations in this archive.
Classic corresponds to original, Selected to selected, Clamp to stop
and Reflect to reflect. Use MT19937 with the original seed and disable
target stopping and partial restarts. Keep and damp are experimental
controls. DE is covered separately.

The `pso_api_boundaries` CTest compares the API and the local prototype
on nearbox and face in 10D with seed 30. Both use the same objective
code. The library supplies all movement and best-point tracking in
the API run. The callback also tracks incumbents independently and the
test checks the returned point, value and sweep count at each budget.

To check all eight objectives against the original archive on the
reference GCC build, run from the source root with a fresh build path.

```sh
CC=gcc CXX=g++ cmake -S tests/pso -B build/profiles -G Ninja -DCMAKE_BUILD_TYPE=Release -DGAUL_BUILD_EXAMPLES=OFF
cmake --build build/profiles --target pso_study
ctest --test-dir build/profiles -R '^pso_api_boundaries$' --output-on-failure
python3 -B tests/pso/api_boundaries.py build/profiles/pso_study --archive docs/pso/boundaries/runs.csv.gz --jobs 6
```

This checks 1,920 runs in 10D and 20D with seeds 30 through 59.
Each run resumes at 20,000 and 100,000 calls and ends at 200,000.
Compare initial and best scores, first target hit, call count and
best coordinates exactly at all 5,760 checkpoints. The API does not
report per-axis repairs, so the comparison excludes this counter.
Floating-point and math library differences can affect replay on
other builds. Keep the local prototype comparison for those builds.

## Reproduction

Build the [standalone target](pso.md) and run from the repository root.
Use a fresh output directory. The number of workers can be reduced.

```sh
python3 -B tests/pso/boundaries.py build/swarm/pso_study build/long --jobs 8
python3 -B tests/pso/boundary_report.py build/long --summary build/long/summary.csv
python3 -B tests/pso/boundary_report.py docs/pso/boundaries
```

The last command checks the [archived runs](pso/boundaries/runs.csv.gz)
and regenerates the [summary](pso/boundaries/summary.csv) in memory.
It checks coverage, objective values, bounds, monotonic best errors,
repair counts and first hits. It also compares the 1,440 original-policy
prefixes for the earlier six functions against the archived GCC data,
including initial scores, final scores, first hits and best coordinates.
Exact replay across different math libraries is not assumed. The CTest
smoke test compares short and long prefixes within the same build.

Each summary row covers 30 seeds. Wins and losses compare strict errors
against stop within the same profile. The columns ending in vs_best
compare against DE/best. Omitted ties equal 30 minus wins and losses.
The improved_since_20k column counts strict decreases relative to the
first checkpoint. The wall columns count best points touching a bound
and the median number of coordinates exactly on a bound per best point.
