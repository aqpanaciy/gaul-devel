# Restarting PSO + Hill and CMA-ES after stagnation

Coordinate probes followed by an elite restart solved all 24 Schwefel
and all 24 ordinary Rastrigin cases for PSO + Hill within 500,000 calls.
On Shifted Rotated Rastrigin, **none of 3,538,754 probes improved the
incumbent** across both solvers and both dimensions. No arm reached the
target on that function.

## Results

Each cell gives **hits out of 12 / median error** across seeds. All
errors at or below 1e-6 count equally. PSO denotes PSO + Hill throughout.

### 500,000 evaluations

| Function | Solver | Base | Fresh | Elite | Jump |
|---|---|---:|---:|---:|---:|
| Rastrigin 20D | PSO | 10 / 9.667e-07 | 0 / 7.96 | 12 / 9.709e-07 | 12 / 9.906e-07 |
| Rastrigin 20D | CMA-ES | 0 / 32.83 | 0 / 14.92 | 0 / 12.44 | 0 / 0.01142 |
| Rastrigin 40D | PSO | 0 / 6.467 | 0 / 39.8 | 0 / 4.975 | 12 / 9.511e-07 |
| Rastrigin 40D | CMA-ES | 0 / 77.61 | 0 / 45.77 | 0 / 40.79 | 0 / 0.05362 |
| Shifted Rotated Rastrigin 20D | PSO | 0 / 17.91 | 0 / 17.41 | 0 / 11.94 | 0 / 9.95 |
| Shifted Rotated Rastrigin 20D | CMA-ES | 0 / 39.3 | 0 / 14.92 | 0 / 15.42 | 0 / 14.43 |
| Shifted Rotated Rastrigin 40D | PSO | 0 / 65.67 | 0 / 64.17 | 0 / 51.98 | 0 / 56.22 |
| Shifted Rotated Rastrigin 40D | CMA-ES | 0 / 74.12 | 0 / 45.77 | 0 / 42.29 | 0 / 43.78 |
| Schwefel 20D | PSO | 0 / 592.2 | 0 / 868.6 | 0 / 473.8 | 12 / 9.665e-07 |
| Schwefel 20D | CMA-ES | 0 / 2635 | 0 / 1609 | 0 / 1026 | 12 / 9.035e-07 |
| Schwefel 40D | PSO | 0 / 1836 | 0 / 3810 | 0 / 1717 | 12 / 9.784e-07 |
| Schwefel 40D | CMA-ES | 0 / 7087 | 0 / 3941 | 0 / 2872 | 4 / 0.3304 |

### 500 ms

| Function | Solver | Base | Fresh | Elite | Jump |
|---|---|---:|---:|---:|---:|
| Rastrigin 20D | PSO | 2 / 2.487 | 0 / 8.955 | 4 / 0.995 | 12 / 9.906e-07 |
| Rastrigin 20D | CMA-ES | 0 / 32.83 | 0 / 21.39 | 0 / 18.9 | 0 / 0.1713 |
| Rastrigin 40D | PSO | 0 / 37.31 | 0 / 42.78 | 0 / 31.34 | 3 / 1.99 |
| Rastrigin 40D | CMA-ES | 0 / 77.61 | 0 / 66.17 | 0 / 72.63 | 0 / 21.77 |
| Shifted Rotated Rastrigin 20D | PSO | 0 / 24.38 | 0 / 18.41 | 0 / 16.42 | 0 / 14.92 |
| Shifted Rotated Rastrigin 20D | CMA-ES | 0 / 39.3 | 0 / 18.41 | 0 / 18.9 | 0 / 18.41 |
| Shifted Rotated Rastrigin 40D | PSO | 0 / 89.05 | 0 / 77.11 | 0 / 89.87 | 0 / 88.55 |
| Shifted Rotated Rastrigin 40D | CMA-ES | 0 / 74.12 | 0 / 74.12 | 0 / 59.7 | 0 / 62.18 |
| Schwefel 20D | PSO | 0 / 740.2 | 0 / 1056 | 0 / 710.6 | 12 / 9.665e-07 |
| Schwefel 20D | CMA-ES | 0 / 2635 | 0 / 1786 | 0 / 1569 | 6 / 0.1758 |
| Schwefel 40D | PSO | 0 / 3622 | 0 / 4244 | 0 / 3514 | 10 / 9.822e-07 |
| Schwefel 40D | CMA-ES | 0 / 7087 | 0 / 5477 | 0 / 5557 | 0 / 629.9 |

## What changed at a restart

- **Schwefel.** Switching from Elite to Jump reduced error for both
  solvers in every paired case at 500,000 calls. With Jump, PSO needed
  a median of one restart in 20D and two in 40D. Its median first hits
  took 39,302 and 79,964 calls. CMA-ES reached the target in all 12
  20D cases but only four in 40D. At 500 ms PSO retained 22 hits
  across dimensions and CMA-ES retained six.
- **Rastrigin.** Fresh starts disrupted PSO, losing all ten baseline
  hits in 20D. Elite reached 12 hits in 20D and zero in 40D. Jump
  solved both dimensions for PSO. CMA-ES with Jump approached the
  solution much more closely than its control but still had zero hits.
- **Shifted Rotated Rastrigin.** Jump improved over Base in 19 of 24
  PSO cases and 23 of 24 CMA-ES cases by calls. The probe counters
  show zero accepted moves in all 48 runs. The full restarts changed
  the search, and the probes consumed evaluations and RNG draws.
  Against Elite, Jump won, lost and tied 9/11/4 times for PSO and
  9/13/2 for CMA-ES. In 40D, Elite with CMA-ES had the lowest median
  error at both final budgets. The best median in 20D was PSO with Jump.

The separable objectives allow one coordinate to move between basins
while keeping other contributions unchanged. The rotated objective
couples coordinates. These observations motivate testing joint moves
along several directions on independent rotations. They do not establish
that rotation alone caused the difference.

Use Jump as a candidate for separable tasks. For coupled tasks retain
Elite as a comparison and test a rule that stops spending calls on
unproductive probes. Do not select one restart policy for all problems
from this study. No public GAUL API or defaults changed.

## Experiment

Use [the previous function definitions, controls and timing protocol](pso-landscapes.md).
Keep PSO + Hill with adaptive covariance and allocation, and the same
positive-weight CMA-ES with step and covariance safeguards. Compare each
solver to its own control. PSO retains its original partial replacement
of particles on collapse in every arm. CMA-ES starts each new search
with identity covariance, step size one and the original population size.

Use seeds 152–163, 20D and 40D, and the same 20 initial points for all
eight arms within a case. Use ordinary Rastrigin as a separable control
alongside Schwefel and Shifted Rotated Rastrigin. The latter uses one
fixed transformation per dimension. Differences between these two
Rastrigin instances include both the shift and the rotation.

| Policy | Response to stagnation |
|---|---|
| Base | Continue the original solver. |
| Fresh | Start over with 20 uniform points. Keep the all-time best only for reporting. |
| Elite | Include the all-time best among the 20 points at each restart. |
| Jump | Try 2,000 coordinate replacements from the all-time best before restarting with the resulting point and 19 fresh points. |

Record a progress event when the current search improves its reference
error by more than one part per million. Reset the reference to the new
error at that event. Restart after at least 10,000 calls without such
progress, checking after a swarm sweep or before a CMA-ES generation.
Do not interrupt a Hill block. Reset the progress clock after the jump
phase. Each restart clears swarm memory, Hill geometry and allocation
history or starts a new CMA-ES distribution. The main RNG stream
continues across these restarts.

Each jump changes one coordinate to a uniform value over its full range.
Cycle through the axes in order, updating the incumbent immediately on
strict improvement. This gives 100 trials per axis in 20D and 50 in 40D
per complete phase. Every trial and each of the 20 new starting points
costs one evaluation, even when re-evaluating the elite. No access to
the optimum, inverse rotation or function decomposition is used.
The comparison with Elite tests whether spending part of the same
budget on probes helps. It does not isolate a probe-only solver.

Score best-so-far error at 50k, 100k, 200k and 500k evaluations, and
independently at 25, 100, 250 and 500 ms. Stop scoring at the first
error ≤ 1e-6. Count all-time best points across restarts. A timed result
uses the median error of three runs per seed. One run also provides
the evaluation checkpoints. This gives 72 cases per arm, 1,728 measured
runs and 9,216 checkpoints. Use six concurrent serial workers on separate
physical cores under WSL2 with GCC Release. Each seed stays on its
assigned CPU across all methods and repeats. Compare timings within this
series. Each function and dimension has just 12 seeds, so the results
are descriptive.

## Reproduction

Build the isolated study as in the [previous experiment](pso-landscapes.md#reproduction).
Run the following on an otherwise idle machine with six available cores.
Adjust CPU IDs to the local topology.

```sh
ctest --test-dir build/swarm -R '^pso_' --output-on-failure
mkdir build/restarts
for i in 0 1 2 3 4 5; do
  taskset -c $((2*i)) python3 -B tests/pso/restarts.py build/swarm/pso_study build/restarts "$i" &
done
wait
python3 -B tests/pso/restart_report.py build/restarts --summary build/restarts
python3 -B tests/pso/restart_report.py docs/pso/restarts
```

The final command verifies the [raw records](pso/restarts/),
[summary](pso/restarts/summary.csv) and [paired comparisons](pso/restarts/pairs.csv).
It checks coverage, objective values, solution bounds, budget limits,
restart and probe counts, paired starts and agreement with the control
before the first restart. In the paired file, wins count cases where
the first arm has lower error, with hits tied and relative tolerance
1e-10. In the summary, resets count full restarts, jumps count individual
coordinate trials and gains count accepted trials. These counters refer
to each checkpoint. The lifts and caps fields retain the previous
whole-run convention.

For Schwefel the Python verifier allows one unit in the last place of
the offset 418.9828872724337 as absolute tolerance. The Windows and
Linux evaluations of 13 stored checkpoints differed by this amount
(5.68e-14). Both the stored and independently recomputed errors must
meet the same strict target classification.
