# Adaptive Hill directions within PSO on the rotated ellipsoid

Use Full with Hill first as a candidate for further tests. Both full
covariance rules with success feedback reached error ≤ 1e-6 in every
20D and 40D trial by 500k. Neither diagonal scaling nor isotropic steps
reached the target even at 1M. Full covariance with the tested preset
decay schedule also missed every target.

This improvement comes from changing the local Hill proposal within
the hybrid. All 400 first hits occurred during Hill blocks. The study
does not isolate the contributions of the swarm or Simplex. Compare
with standalone adaptive Hill on fresh rotations and seeds before
adopting a default. Measure time as well as calls because dense matrix
updates and sampling add work per evaluation.
The [follow-up comparison](pso-race.md) measures these costs on new
rotations and seeds with standalone Hill Climbing and CMA-ES controls.

## First hits

Each row uses 50 seeds. H starts with Hill and S with Simplex. The
last two columns count objective evaluations from swarm initialisation
through the first hit, including all solvers.

| D | Proposal | Start | Hits 200k | Hits 500k | Median calls | Latest hit |
| ---: | --- | --- | ---: | ---: | ---: | ---: |
| 20 | Direction | H | 50 | 50 | 61,084.5 | 95,751 |
| 20 | Direction | S | 50 | 50 | 61,317 | 105,144 |
| 20 | Full | H | 50 | 50 | 60,385 | 92,461 |
| 20 | Full | S | 50 | 50 | 60,591.5 | 113,805 |
| 40 | Direction | H | 9 | 50 | 213,279.5 | 261,360 |
| 40 | Direction | S | 5 | 50 | 241,035 | 301,869 |
| 40 | Full | H | 13 | 50 | 213,389.5 | 257,070 |
| 40 | Full | S | 6 | 50 | 236,099 | 275,809 |

Direction normalises each transformed draw. Full retains its length.
In 20D Full was earlier in 41/50 H pairs and 38/50 S pairs. In 40D
it was earlier in 27/50 H pairs and 34/50 S pairs. Direction H had a
slightly lower 40D median. Full H had the most hits by 200k and the
earliest last hit there. Comparing orders within Full, H was earlier
in 32/50 pairs in 20D and 37/50 in 40D. Within Direction the counts
were 34 and 46.

## What did the alternatives learn?

Median errors at one million evaluations for the four proposals with
zero hits follow. Lower is better.

| Proposal | 20D H | 20D S | 40D H | 40D S |
| --- | ---: | ---: | ---: | ---: |
| Coordinate | 2.221 | 1.892 | 20.95 | 19.49 |
| Isotropic | 3.470 | 3.676 | 26.61 | 25.30 |
| Diagonal | 1.511 | 1.311 | 23.57 | 23.96 |
| Scheduled | 21.02 | 21.48 | 30.78 | 28.33 |

Diagonal scaling beat the coordinate control in 36/50 pairs for each
order in 20D but only 5/50 H and 1/50 S in 40D. With feedback, learning
cross-coordinate terms made the largest difference. Even fixing the
length of each transformed proposal at the current global scale worked.

Scheduled illustrates a failure of one particular schedule. In 40D
the median number of accepted Hill proposals by 1M was one for H and
zero for S. The estimated shape stayed close to identity. In 20D the
median effective rank instead fell to about one. Full with feedback
ended near 2.8 in 20D and 5.5 in 40D. The schedule comparison includes
changes in the allocation and switching decisions induced by the
different rewards.

## Protocol

Retain the [million-call study](pso-million.md) profile, including adaptive
budget allocation, adaptive solver choice and Simplex Rebase. Change only
the proposal made by the Hill Climbing callback. H and S denote starting
with Hill and Simplex respectively. Both orders run both methods. The
budget and solver controllers remain free to react to the new proposals.

Use the same 50 seeds (80 through 129), 20 particles and blocks of 2,000
calls. At 20D and 40D run each order with five new proposal rules.
The 1,000 trajectories cost one billion evaluations on GCC 15.2 Release
under WSL. Record 200k, 500k and 1M without stopping on success. Reuse 200
archived coordinate controls. All comparisons use the same rotated
ellipsoid and reused seeds. No time comparison or independent test on
other rotations is implied.

### Proposal rules

Coordinate is the previous next-ascent rule, which changes one allele
at a time and adapts each coordinate's step and sign separately. Each
new rule proposes a vector from the current Hill parent. GAUL retains
the point only on strict improvement. The candidate is clipped to the
same box as before. Draw independent standard normals z by Box-Muller on
a separate MT19937 stream seeded with the trial seed XOR 0x9e3779b9.
The swarm and Simplex streams are unchanged.

| Name | Proposal before clipping | Step control |
| --- | --- | --- |
| Isotropic | σ z | Success feedback |
| Diagonal | σ L z, diagonal L | Success feedback |
| Direction | σ √D L z / ‖L z‖ | Success feedback |
| Full | σ L z | Success feedback |
| Scheduled | σ L z | Predetermined decay |

All new rules start with σ = 0.1. Feedback multiplies σ after each Hill
proposal by exp((success − 0.2) / (1 + D/2)), where success is 1 or 0.
The scheduled control sets σ after k Hill attempts to 0.1 × 10^(−k/20000).
Clamp σ to [1e-14, 1]. The schedule was added after the initial 20D
comparison as a sensitivity check. Its decay rate was not tuned.

### Estimating the proposal covariance

Start the shape matrix C and sampling factor L at identity and the path
p at zero. Retain them across Hill blocks. Isotropic keeps identity.
For the remaining rules use only successful Hill displacements Δx
after clipping. With c = 2/(D+2) and r = 2/(D²+6), update

```
p ← (1 − c) p + √(c(2 − c)) Δx / σ
A ← (1 − r) C + r p pᵀ
C ← (1 − 1e-10) D A / trace(A) + 1e-10 I
```

Diagonal discards cross terms. Every D accepted proposals recompute
the lower Cholesky factor L of C. Trace normalisation separates the
root mean square length σ √D from the shape of the distribution before
clipping. Direction also fixes the length of every proposal to σ √D.
This comparison removes radial variation, which includes variation in
the length of z. The estimator learns a proposal shape from successful
search paths. It never uses the analytic rotation, objective weights,
gradients or extra evaluations.

Effective rank is trace(C)² / sum(Cᵢⱼ²). The off-diagonal fraction is
the share of that sum outside the diagonal. Both describe the current
estimate at a checkpoint, which may have changed since the last factor
refresh. Continued adaptation after a hit can affect these diagnostics.
The low-curvature error share uses the known rotation only after a run.

## Reproduction

Use fresh output directories from the repository root.

```sh
cmake -S tests/pso -B build/swarm -G Ninja -DCMAKE_BUILD_TYPE=Release -DGAUL_BUILD_EXAMPLES=OFF
cmake --build build/swarm --target pso_study
ctest --test-dir build/swarm -R '^pso_' --output-on-failure
python3 -B tests/pso/geometry_study.py build/swarm/pso_study build/geometry --jobs 12
python3 -B tests/pso/geometry_report.py build/geometry --summary build/geometry/summary.csv
python3 -B tests/pso/geometry_report.py docs/pso/geometry
```

The last command checks the [20D](pso/geometry/runs20.csv.gz) and
[40D](pso/geometry/runs40.csv.gz) archives and regenerates the
[summary](pso/geometry/summary.csv) in memory. It verifies case coverage,
decision traces, budgets, objectives, pairing through the first Hill
proposal, acceptance counts and matrix diagnostics. The C contract
checks Cholesky reconstruction, sign of learned cross terms, direction
length and response to successes and failures.

Summary rows cover 50 seeds. Error wins and losses tie all hits at the
target. Median first-hit evaluations exclude failures. Earlier and later
counts use only shared successes against Full at the same dimension,
order and checkpoint.

The first four proposals were run together. The supplementary Scheduled
batch repeated seed 80 for all four proposals, both dimensions and both
orders. All 48 checkpoint records matched including the traces. Eight
coordinate runs with seeds 80 and 129 reproduced all 24 archived rows.
