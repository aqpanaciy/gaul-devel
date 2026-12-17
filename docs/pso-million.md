# PSO at 500,000 and one million evaluations

On Rosenbrock most of the 20D gain arrived by 500,000 calls. The
40D runs benefited most from the next 500,000. On the rotated ellipsoid
even one million calls left every run above the target. Treat the two
functions separately when deciding whether to increase the budget.

## Rosenbrock

Hits count errors at most 1e-6 out of 50 paired seeds per row. H starts
with Hill Climbing and S starts with Simplex. Full combines adaptive
allocation, solver switching and Simplex Rebase. Fixed allocates 20%
to alternating solvers and starts a fresh Simplex each time.

| Dimension | Policy | Hits 200k | Hits 500k | Hits 1M | Median error 200k | Median error 500k | Median error 1M |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| 20D | Full H | 0 | 38 | 40 | 0.001618 | 1.149e-7 | 6.484e-15 |
| 20D | Full S | 0 | 37 | 40 | 0.001223 | 1.340e-7 | 2.867e-15 |
| 20D | Fixed H | 0 | 1 | 11 | 0.8545 | 0.007121 | 4.258e-5 |
| 20D | Fixed S | 0 | 1 | 11 | 0.7093 | 0.006405 | 3.491e-5 |
| 40D | Full H | 0 | 3 | 22 | 11.64 | 0.008322 | 1.769e-6 |
| 40D | Full S | 0 | 1 | 20 | 5.804 | 0.02795 | 7.321e-6 |
| 40D | Fixed H | 0 | 0 | 0 | 25.52 | 12.97 | 1.049 |
| 40D | Fixed S | 0 | 0 | 0 | 25.90 | 4.956 | 1.004 |

In 20D both full orders reached the same 40 seeds by 600k. Neither
added hits in the final 400k. In 40D the orders shared 13 successes,
with nine unique to H and seven unique to S at one million. H gained
19 hits after 500k and S also gained 19. The two-hit lead for H is
small relative to the number of cases in which the orders disagree.

### Where did the misses end?

A cluster around error 3.986624 prompted a separate diagnostic.
Starting at (-1, 1, ..., 1), Newton iteration on the Rosenbrock
gradient found a stationary point with first coordinate about -0.9932861.
The maximum absolute gradient component was below 1e-10 and all
elimination pivots of the symmetric tridiagonal Hessian were positive,
consistent with a strict local minimum. This calculation uses the known
test function after the runs and never supplies points to PSO.

| Full policy | Hits at 1M | Misses within 0.01 of local minimum | Other misses with error at most 1e-4 |
| --- | ---: | ---: | ---: |
| 20D H | 40 | 10 | 0 |
| 20D S | 40 | 10 | 0 |
| 40D H | 22 | 16 | 12 |
| 40D S | 20 | 18 | 12 |

Distance is Euclidean in the original coordinates. The 20D misses were
all within 0.000006 of that minimum. Testing escape from this region
looks more promising there than extending every run. In 40D an extra
budget may still help the 12 near-target misses per order. Proximity
alone cannot predict success.

## Rotated ellipsoid

No policy reached the target. The following entries are median errors.

| Dimension | Policy | 200k | 500k | 1M |
| --- | --- | ---: | ---: | ---: |
| 20D | Full H | 18.68 | 7.878 | 2.221 |
| 20D | Full S | 29.21 | 7.229 | 1.892 |
| 20D | Fixed H | 46.89 | 25.55 | 11.04 |
| 20D | Fixed S | 42.37 | 25.72 | 10.61 |
| 40D | Full H | 36.58 | 29.05 | 20.95 |
| 40D | Full S | 34.29 | 27.88 | 19.49 |
| 40D | Fixed H | 35.77 | 32.34 | 27.91 |
| 40D | Fixed S | 35.63 | 32.14 | 26.24 |

Every run improved in both intervals. At 1M, Full S beat Full H in
32/50 pairs in 20D and 26/50 in 40D. Each full policy beat its matched
fixed control in all 50 pairs in 20D. In 40D H won 48 and S won 50.

The full policies spent about 48% of all calls on local search in 20D
and 44% in 40D. In the last 500k, Hill took about three quarters of
local blocks in 20D and four fifths in 40D. To locate residual error,
apply the benchmark rotation to the final point and split the weighted
sum of squares into two equal groups of axes. Weights range from 1 to
1e6. In both dimensions and both full orders the median share on axes
with weights below 1,000 exceeded 99.9% at 1M. A useful next experiment
would adapt search directions and step scales to the observed geometry.
This diagnostic does not establish which operator caused the imbalance.
The [search direction study](pso-geometry.md) follows up with
isotropic, diagonal and full covariance proposals.

## All six functions

Hits out of 300 per row use the same threshold at every checkpoint.

| Dimension | Policy | 200k | 500k | 1M |
| --- | --- | ---: | ---: | ---: |
| 20D | Full H | 100 | 165 | 188 |
| 20D | Full S | 101 | 167 | 189 |
| 20D | Fixed H | 100 | 123 | 161 |
| 20D | Fixed S | 101 | 130 | 161 |
| 40D | Full H | 98 | 103 | 124 |
| 40D | Full S | 99 | 101 | 127 |
| 40D | Fixed H | 100 | 100 | 103 |
| 40D | Fixed S | 100 | 100 | 106 |

At 1M the two full orders differed on just three 20D cases, two for S
and one for H. In 40D, 14 were unique to S and 11 to H. The small net
lead of S across functions depends on ordinary Rastrigin. In 40D it
reached seven targets there against two for H, offsetting H's two extra
Rosenbrock hits. In 20D the counts on Rastrigin were 49 and 48 versus
50 for both fixed controls. All policies reached all Sphere and Ackley
targets by 500k. None reached shifted rotated Rastrigin.

The larger budgets make the full policy more attractive on this suite.
At 1M it gained 27 or 28 hits over matched alternation in 20D and 21
in 40D for either order. The results support keeping both starting
orders available. They do not establish a general advantage for S.

## Protocol and checks

Reuse the [validation cases](pso-validation.md) at 20D and 40D with
seeds 80 through 129. Keep the 20-particle profile, 2,000-call blocks,
boundary reflection, global guide and collapse restart unchanged.
Each of six functions contributes 400 trajectories across two dimensions
and four policies. This gives 2,400 runs, 7,200 observations and 2.4
billion objective evaluations on GCC 15.2 Release under WSL. These are
paired extensions of the validation sample. They provide no independent
new seeds or wall-clock comparison.

Each process runs to 1M even after a hit. It records the best solution
at 200k and 500k without resetting the swarm, local state, budget policy,
solver rewards or random streams. Both checkpoints fall on a block
boundary. A boundary inside a swarm phase leaves the remainder of that
phase for the next interval. Trace entries cover only complete cycles
since the last record. Counters and first-hit indices are cumulative.

The verifier joins trace segments and replays all three prefixes. It
checks coverage, budgets, first hits, monotonic errors, objective values,
solver choices and Simplex starts. It compares all 200k results including
best coordinates and complete decision traces with the prior archive.
One diagnostic can differ. The old run closed a suspended Simplex at
200k, rejecting any remaining requests from that iteration. The live
solver can be suspended during PSO or Hill blocks. The verifier allows
the old skipped count to exceed the new count by at most 2D+1 only for
Rebase after Simplex ran. An iteration can spend D evaluations
rebuilding vertices, two on reflection and contraction, and D on
shrinking. At least one was charged before suspension. Rejected requests
never evaluate the objective.

All 2,400 prefixes matched, with 465 differences in that counter. An
instrumented 20D run on shifted rotated Rastrigin (seed 91, Full S)
confirmed that a checkpoint during a rebuild left 22 pending requests.
A separate build stopped at 500k for seeds 80 and 129. All 96 cases
matched the corresponding intermediate records, including traces,
with 23 differences in the same counter.

## Reproduction

Run from the repository root in new build and output directories.

```sh
cmake -S tests/pso -B build/swarm -G Ninja -DCMAKE_BUILD_TYPE=Release -DGAUL_BUILD_EXAMPLES=OFF
cmake --build build/swarm --target pso_study
ctest --test-dir build/swarm -R '^pso_' --output-on-failure
python3 -B tests/pso/million.py build/swarm/pso_study build/million --jobs 12
python3 -B tests/pso/million_report.py build/million --summary build/million/summary.csv
python3 -B tests/pso/million_report.py docs/pso/million
```

The last command checks the six [function archives](pso/million/) and
recomputes the [summary](pso/million/summary.csv) in memory. Each row
covers 50 seeds. Median first-hit evaluations exclude failures. Mean
probes count local evaluations per run. Block counts cover only the
current interval. Improved misses include new hits among previous
misses. Near-target misses have error in (1e-6, 1e-4]. The local minimum
and low-curvature diagnostics apply only to their respective functions.

Order comparisons change the initial solver within the same policy.
Policy comparisons keep the starting solver and change between full and
fixed. Wins and losses compare final errors with all hits tied. Only
and missed count cases where exactly one of the two attained the target,
favouring the row and its comparator respectively.
