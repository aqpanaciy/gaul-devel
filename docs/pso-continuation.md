# Short Simplex blocks and state retention in PSO

For long runs on these cases prefer **400 evaluations with conditional
rebuilding (rebase)** when ranking final errors. Retain the fresh control.
Keeping the same simplex for the entire run generally hurt performance.
The best rank did not consistently yield more hits at the 1e-6 target.

## Results

Each entry gives mean rank among 12 variants (lower is better) and
target hits out of 120 after 200,000 evaluations. The last column is
the mean number of calls to ga_simplex_double under rebase.

| D | Block | Fresh rank / hits | Resume rank / hits | Rebase rank / hits | Rebase starts |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 20 | 50 | 6.17 / 40 | 8.80 / 40 | 5.75 / 41 | 635.49 |
| 20 | 100 | 6.77 / 40 | 7.96 / 41 | 4.90 / 40 | 289.55 |
| 20 | 200 | 6.38 / 40 | 7.90 / 40 | 5.23 / 41 | 148.66 |
| 20 | 400 | 5.91 / 40 | 7.39 / 40 | **4.83 / 41** | 77.08 |
| 40 | 50 | 6.79 / 35 | 8.59 / 27 | 5.78 / 33 | 695.67 |
| 40 | 100 | 6.46 / 31 | 8.42 / 24 | 5.68 / 31 | 363.69 |
| 40 | 200 | 5.73 / 40 | 8.62 / 27 | 4.91 / 40 | 185.35 |
| 40 | 400 | 4.99 / 39 | 7.81 / 29 | **4.23 / 39** | 92.24 |

At 20k calls, fresh with 50 scored best at D = 20 (5.75). At D = 40
fresh and rebase with 400 tied at 5.25. At 100k and 200k, rebase with
400 led both dimensions. At 200k it also led when all hits were tied,
with capped ranks 5.56 and 5.48. The strict rank gap between rebase
with 400 and 100 at D = 20 was only 0.07.

### What changed at 400 calls

Compared with fresh at the same length, rebase had 73 wins, 20 losses
and 27 ties at D = 20, and 64 wins, 16 losses and 40 ties at D = 40.
Together, Sphere and Ackley accounted for 37 of those wins at D = 20
and 35 at D = 40.
Many improvements were below the target. At D = 20 the only extra hit
was on Rastrigin. At D = 40 fresh and rebase both missed one Ackley
target. Both reached all 20 Ackley targets at length 200.

On the rotated ellipsoid, rebase beat fresh in 19/20 pairs at D = 20
and 15/20 at D = 40. Median errors fell from 42.7 to 37.3 and from
34.9 to 33.8. Rebase averaged 42.05 and 84.6 starts per 100 blocks on
this function. On Rosenbrock the swarm improved between every pair of
blocks, so rebase made 100 starts and exactly matched fresh on every
seed. Resume raised median Rosenbrock error from 0.299 to 12.7 at
D = 20 and from 18.1 to 37.1 at D = 40.

No variant reached the target on Rosenbrock, the rotated ellipsoid or
shifted rotated Rastrigin. In 40 dimensions only Sphere and Ackley
contributed hits. With 400 calls, resume hit only 9/20 Ackley targets
against 19/20 for fresh. Preserving local progress can help when PSO
stalls, but a simplex that never follows swarm improvements can spend
the remaining local budget around an outdated point.

## Protocol

Retain the [allocation study](pso-allocation.md) settings at D = 20 and
40. Each dimension has 120 cases from six functions and seeds 60–79.
The selected swarm uses 20 particles, fixed inertia 0.7298, accelerations
2 and 1, speed limit 5, global guidance, reflection and a partial restart
on collapse. Its MT19937 stream is independent of GAUL Simplex.

Run 4B swarm evaluations followed by B local evaluations per cycle.
The first swarm phase includes initialisation. Every run receives 160,000
swarm and 40,000 Simplex evaluations. Checkpoints at 20k, 100k and 200k
include 4k, 20k and 40k local calls. Each local block starts after a whole
swarm sweep, including for B = 50. Only completed objective calls count.

| B | Local blocks | Initial vertices as % of a fresh block at D = 20 / 40 |
| ---: | ---: | ---: |
| 50 | 800 | 42 / 82 |
| 100 | 400 | 21 / 41 |
| 200 | 200 | 10.5 / 20.5 |
| 400 | 100 | 5.25 / 10.25 |

GAUL evaluates D + 1 points to initialise a simplex, including the
incumbent. These are scored points and can improve the answer. The
percentages exclude internal restarts and do not measure elapsed time.

## State policies

* **Fresh** starts a new ga_simplex_double call at the current best in
  every block. This is the previous control at B = 400.
* **Resume** uses one call for the entire 40,000-point local trajectory.
  Improvements are shared with the swarm after each block. Better points
  found by PSO are retained globally but do not move the live simplex.
* **Rebase** continues the same call unless the intervening swarm phase
  strictly improves the incumbent. In that case the next block starts a
  new simplex at the new best.

The adapter pauses inside the evaluation callback after scoring the last
point in the block. The same sequential thread runs the intervening
swarm sweeps before returning to GAUL. This retains the ordered vertices,
scores, working buffers, coefficients, pending branch and random stream
even mid-iteration. Simplex's internal convergence restarts remain active.
Nothing is serialised to disk. The mechanism supports in-process
continuation only and leaves the public GAUL API unchanged.

At a rebuild or final cutoff, further requests in the current iteration
are rejected without calling the objective. A new simplex uses an
initial radius of 0.1, halved after each unsuccessful block down to
1e-10. This external radius applies only at the next new call. A
continuing simplex keeps its own internal parameters. Strict local
improvements enter the swarm through the same elite update as before.
The counts of starts exclude internal Simplex restarts. Overtakes count
intervening swarm phases with a strict improvement, excluding the first
phase before local search begins.

## Reproduction and checks

Build the [standalone target](pso.md). The archived experiment used
GCC Release on WSL2. Adjust the worker count as needed. Run from the
repository root using a fresh directory.

```sh
python3 -B tests/pso/continuation.py build/swarm/pso_study build/short --jobs 10
python3 -B tests/pso/continuation_report.py build/short --summary build/short/summary.csv
python3 -B tests/pso/continuation_report.py docs/pso/continuation
```

The last command checks the [runs](pso/continuation/runs.csv.gz) and
regenerates the [summary](pso/continuation/summary.csv) in memory.
Checks cover all 2,880 trajectories and 8,640 nested checkpoints,
including first-hit phases, solver starts, swarm restarts, recorded
best points, budgets and paired starts. The 240 fresh 400-call results
must match the prior archive at 200k. The C contract compares all 4,000
scored vectors in a 40D run divided into 80 blocks with the uninterrupted
Simplex trajectory from the same starting point and RNG seed.

Each summary row covers 20 seeds. Strict wins and losses compare errors
against fresh at the same length and against the earlier 400-call control.
Mean ranks use all 12 variants within each function, dimension and seed
with average ranks for ties. The capped rank treats errors at or below
1e-6 as equal. These are paired descriptive comparisons on reused cases,
without an independent selection set or a wall-clock comparison.
