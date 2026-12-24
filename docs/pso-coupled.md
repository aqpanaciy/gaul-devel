# Coupled variables and public PSO hybrids (0.1853, step 8.4)

**Keep local search and restarts optional.** Hill Climbing reduced the
error on rotated Rosenbrock in all 36 pairs against plain PSO. On
shifted rotated Rastrigin in 40D, the same allocation lost 16 of 18
pairs. On the rotated ellipsoid the preferred local method changed
between 20D and 40D. No configuration reached error at most 1e-6 in
the 972 rotated trials. Differences below describe residual error.

## What rotation changes

Earlier GAUL experiments motivate three controls.

* [DE rotations](de-rotation-0.1853.md) and [covariance crossover](de-basis-0.1853.md)
  showed that changing the crossover frame recovered missed Rosenbrock
  and ellipsoid targets. A forced eigenframe also lost all 32 strict
  successes on axis-aligned Rastrigin. [Curvature estimates](de-recovery-0.1853.md)
  recovered Rastrigin directions in smooth cases. [Robustness](de-robustness-0.1853.md)
  and [scaling](de-scaling-0.1853.md) tie the results to noise, dimension,
  population and budget.
* The [larger PSO budget](pso-million.md) helped Rosenbrock but left the
  rotated ellipsoid unsolved even at one million evaluations. In the
  [geometry study](pso-geometry.md), full covariance and success feedback
  changed that result. [Standalone adaptive Hill](pso-race.md) then beat
  both hybrids in calls to target on new ellipsoid rotations.
* [Elite and Jump](pso-full-restarts.md) showed that successful single-axis
  probes on Schwefel rarely transferred to a fixed rotated Rastrigin.
  This study varies the rotation and separates local search from restarts.

These earlier experiments used different solvers, budgets and instances.
The new paired trials use only the public [PSO and local API](pso-api.md).
They cannot rank DE against PSO. Covariance adaptation, parallel PSO and
multiple swarms remain outside this study and Benchmark Suite v1 is unchanged.

## Median final error on dense rotations

Each row pools three rotations and six paired seeds per rotation.
Columns are plain PSO, Hill Climbing (H) and bounded Nelder-Mead (S)
under each restart policy. Lower is better. Equal printed values can
hide small differences.

| Objective | D | Plain | H | S | Elite | Elite+H | Elite+S | Jump | Jump+H | Jump+S |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| Rosenbrock | 20 | 18.393 | 8.8943 | 13.572 | 16.289 | 8.8943 | 13.453 | 15.859 | 8.8943 | 12.726 |
| Rosenbrock | 40 | 241.04 | 38.374 | 38.531 | 88.921 | 38.158 | 38.469 | 91.453 | 37.841 | 38.384 |
| Ellipsoid | 20 | 1473 | 1155.9 | 277.87 | 1422.9 | 1068.5 | 253.01 | 1427.5 | 1058.1 | 252.56 |
| Ellipsoid | 40 | 19902 | 7374.1 | 12536 | 13801 | 4718.2 | 9450.1 | 15591 | 4770.2 | 7999.8 |
| Rastrigin | 20 | 48.753 | 56.215 | 55.718 | 48.753 | 56.215 | 55.718 | 48.753 | 56.215 | 55.718 |
| Rastrigin | 40 | 118.4 | 136.31 | 138.3 | 118.4 | 136.31 | 138.3 | 118.4 | 136.31 | 138.3 |

### Contributions and adverse cases

For each configuration the [report](../tests/pso/coupled_report.py)
compares paired errors against plain PSO, the same restart without
local search and the same local search without restart. Absolute
differences up to 1e-10 count as ties.

* **Rosenbrock.** In 20D, Jump triggered in only one of 18 Hill runs.
  In 40D, adding Jump to Hill won 16 pairs and tied two. Adding Hill
  to Jump won 15 and lost three. The large improvement over plain PSO
  came mostly from the local allocation. In the unrotated 40D control,
  Simplex alone had median error 34.43 against 79.84 for Hill.
* **Ellipsoid.** In 20D, Simplex beat plain PSO 17 times and lost once.
  Adding Jump to Simplex helped six times and tied 12. In 40D, adding
  Elite to Hill improved 14 pairs and tied four. Hill improved all 18
  Elite runs. On the identity matrix Jump+Hill reached the target in
  all six seeds at each dimension. All these hits disappeared on rotation.
* **Shifted Rastrigin.** In 40D, allocating 20% to Simplex lost 15
  pairs against plain PSO. Adding Elite to plain PSO won 17 and tied
  one, but the paired median error reduction was only 0.00314. Across
  both dimensions and all local choices, Jump accepted just 66 of
  1,053,900 probes. In 20D, Jump+Hill reached the target in all six
  axis-aligned trials and zero of 18 rotated trials. The shift was
  identical. Allocating calls to coordinate moves did not reliably
  escape these coupled minima.

The identity controls produced 74 hits in 324 trials. The six seeds
repeat across frames, so the 18 pairs per cell are descriptive. This
fixed allocation and single step size do not determine an optimal policy.

## Reproducible instances

All input axes have bounds [-5,5]. Let z = Q(x - s), indexed from zero.
Only x is bounded. The known optimum is x = s with value zero, checked
by the [C worker](../tests/pso/coupled.c) before each group.

| Function | s | Objective |
|---|---|---|
| Rosenbrock | All ones | With y = 1 + z, sum 100(yᵢ₊₁ − yᵢ²)² + (1 − yᵢ)² over adjacent pairs |
| Ellipsoid | All zeros | Sum 10^(6i/(D−1)) zᵢ² |
| Rastrigin | +1.25 on even axes, −1.25 on odd axes | Sum zᵢ² + 10(1 − cos(2πzᵢ)) |

The [DE generator](../benchmarks/continuous/rotation.py) applies D
Householder reflections, a proper rotation for these even dimensions.
Frame 0 is identity. Frames 841, 842 and 843 seed Python Random with
644000 + 10D + frame, giving 645041–645043 in 20D and 645241–645243 in
40D. The [archive](pso/coupled/) contains all eight matrices, the
[raw runs](pso/coupled/runs.csv) and [SHA-256 hashes](pso/coupled/SHA256SUMS).
The largest absolute entry of QQᵀ − I was 7.78e-16 or less, below the
1e-12 rejection threshold. Use the archived matrices for exact replay.

## Schedule and verification

MSVC 19.52 x64 Release, Python 3.14, built-in seeds 84001–84006, Selected,
20 particles, Clamp. The [driver](../tests/pso/coupled.py) pairs all
nine policies on the same initial swarm and checks the initial best in
the report. Each run spends 100,000 calls including initialisation,
restart probes and fresh slots. The target records a first hit without
stopping. Optimum checks and independent final point verification do
not feed the optimiser. The design totals 129.6 million solver calls.

Elite and Jump use the 8.3 defaults of 10,000 calls, relative gain 1e-6
and 2,000 probes for Jump. Hybrids spend 100 blocks of 200 calls with
initial step 0.1. Schedule block k at 760 × k swarm calls (k = 1 through
100, including restart costs). Complete an active pass first. A Jump
pass can cross several milestones, so catch up with consecutive blocks.
Leave 4,000 swarm calls in reserve to accommodate the last pass of up
to 2,020 calls. Finish any remaining budget with PSO. This fixes the
local allocation even when policies restart at different times.

From the repository root in an environment with a C compiler and Ninja,
use a new output directory. Multiple workers run independent cases.

```sh
cmake -S tests/pso -B build/coupled -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build/coupled --target pso_coupled
ctest --test-dir build/coupled -R '^pso_coupled$' --output-on-failure
python -B tests/pso/coupled.py build/coupled/pso_coupled build/new-cases --jobs 6
python -B tests/pso/coupled_report.py build/new-cases
python -B tests/pso/coupled_report.py docs/pso/coupled
```

Append .exe on Windows. The CTest checks the archive and repeats one
nine-policy group on the current build. On the original build add
`--replay build/coupled/pso_coupled.exe` to the last command to compare
54 records exactly. Floating-point results may vary across compilers.
