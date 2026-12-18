# Recovering hidden crossover directions (6.4.6)

**Use the single-anchor central Hessian as the next experimental
candidate for rotated Rastrigin.** It recovered all 288 strict hits
including all 96 fresh cases. Its mean first hit was 66093 calls,
about 507 more than the diagnostic using the true axes. Three anchors
improved alignment but cost more without gaining hits. Keep GAUL
defaults unchanged. These deterministic, smooth tests do not establish
reliability under noise, in high dimensions or on arbitrary objectives.

## Results

The study used 4032 trials and 403.2 million objective calls, including
1307520 probes. All 1152 overlapping controls reproduced their initial
population hashes, final errors and first strict hits from 6.4.5.
Repeating every configuration for seeds 185390, 185500 and 185508
reproduced all 504 selected rows exactly. All eight GCC benchmark
tests passed. The basis and replay tests also passed with ASan/UBSan,
MSVC x86 and x64, and MinGW-w64 x64.

### Rotated Rastrigin

Strict hits at 1e-6 for JADE and SHADE together. Score is median final
alignment on fresh cases. Cost is mean calls to target across both
blocks, charging 100000 calls for a miss.

| Frame | Prior rotations /192 | Fresh /96 | Fresh score | Cost |
| --- | ---: | ---: | ---: | ---: |
| Axes | 0 | 0 | 0.185234 | 100000 |
| Population covariance | 0 | 0 | 0.165995 | 100000 |
| Successful steps | 0 | 0 | 0.177839 | 100000 |
| Directional | 191 | 93 | 0.99999765 | 66733 |
| Hessian | 192 | 96 | 0.99999918 | 66093 |
| Multi | 192 | 96 | 0.99999996 | 67028 |
| Known axes (diagnostic) | 192 | 96 | 1 | 65587 |

On fresh rotations the single Hessian reached the target in all 24
cases per method and size. Mean first hits in 10D were 39285 calls
for JADE and 53448 for SHADE. In 20D these rose to 77159 and 94829.
The slowest SHADE 20D run used 98183 calls. The budget margin is small.
Directional probing missed four times. Two misses shared the same
20D point set (rotation 7, seed 185511). Even alignment above 0.999998
did not guarantee success for SHADE on rotation 9, seed 185513.

The identity Rastrigin control retained 32/32 hits with each curvature
method and original coordinates. Population covariance and successful
steps both scored 0/32. The directional history learned from successful
steps did not identify this periodic structure.

### Other rotated functions

Each cell covers 96 trials. Values give hits and mean capped calls.

| Frame | Ellipsoid | Rosenbrock |
| --- | ---: | ---: |
| Axes | 63 / 63609 | 80 / 68619 |
| Population covariance | 96 / 23773 | 96 / 54042 |
| Successful steps | 96 / 32904 | 95 / 59782 |
| Directional | 96 / 22686 | 95 / 56130 |
| Hessian | 96 / 22892 | 95 / 56256 |
| Multi | 96 / 23885 | 96 / 57445 |
| Known axes | 96 / 22454 | 96 / 57045 |

Successful steps achieved median alignment 0.921 on Ellipsoid and
recovered all 33 misses of the original crossover without probing.
Population covariance reached the same count sooner. On Rosenbrock,
population covariance had the lowest mean capped cost despite a
median alignment of only 0.207. The optimizer benefits from directions
adapted to the local valley even if they differ from the rotation axes.

## Design

Keep the [6.4.5](de-basis-0.1853.md) JADE and SHADE population, mutation,
selection and archive settings. Disable restarts. Run one sequential
process per trial, with several processes in parallel. Compare objective
calls only. Use all previous identity and rotation cases for Ellipsoid,
Rosenbrock and Rastrigin in 10D and 20D. For the independent Rastrigin
block cross rotation indices 7 through 9 with seeds 185508 through
185515. Generate the matrices as in [6.4.4](de-rotation-0.1853.md).
Report this block separately. Reusing seeds across rotations means the
paired cases are not independent samples of different functions.

The 100000 calls include the initial 100 points, all curvature probes
and every DE trial. Record best error and first hits for every call.
A probe may improve the recorded best but never replaces a population
member. Stop exactly at the budget, even during the last generation.
The optimum check when loading a matrix is an external fixture test
shared with 6.4.4. Its result is unavailable to the optimizer.

### Crossover frames

- **axes** and **eigen** repeat the original crossover and the population
  covariance method. **known** uses the actual rotation for diagnosis.
  The other policies have no access to the true axes during selection.
- **steps** starts in search coordinates. For each strictly improving
  DE proposal after clipping, normalize its displacement to unit length
  and update an exponentially weighted second moment with weight 0.001.
  Ignore squared lengths below 1e-280. Diagonalize every ten generations.
  This method uses no extra objective calls.
- **directional** estimates second differences along each coordinate
  and each sum of two unit coordinate directions. Subtract the two
  diagonal contributions from the latter difference and halve the
  remainder to estimate the cross term.
- **hessian** replaces each mixed estimate with the central four-corner
  difference. **multi** sums three such matrices before diagonalization.
  Scaling all entries by a common factor leaves the frame unchanged.

Use the best initial individual as the anchor, or the three best for
multi. Move each coordinate at least two steps inside its bounds.
The step h is 0.0005 times the search interval. Re-evaluate the center
of each stencil and charge the call even when the point is unchanged.
The probes estimate a symmetric matrix proportional to the local Hessian.
Use its eigenvectors for the entire DE run, including directions of
negative curvature. Do not divide the DE step by the eigenvalues.

| Estimator | Probe count in D dimensions | 10D | 20D |
| --- | --- | ---: | ---: |
| Directional | D² + D + 1 | 111 | 421 |
| Hessian | 2D² + 1 | 201 | 801 |
| Multi | 3(2D² + 1) | 603 | 2403 |

### Interpreting alignment

For estimated orthonormal rows u and true rotation rows q, report
the sum of (u_i dot q_j)^4 over all i,j divided by D. The score is
between 1/D and 1. Signs and permutations do not affect it. A score of
one means exact recovery up to those symmetries. Record the score for
the frame used at generation 101 and the final frame. Never use the
score to steer the solver.

For a rotated sum of univariate functions, the true Hessian in search
coordinates is Q-transpose times a diagonal matrix of local second
derivatives times Q. Repeated curvatures can make individual axes
unidentifiable at a single point. Rastrigin has equal curvatures at
the optimum, which motivates probing away from it. Rosenbrock has
mixed derivatives even before rotation. Its local eigenvectors need
not recover Q, so alignment alone cannot predict its performance.

## Reproduction

Use the [build guide](../benchmarks/README.md). The reference worker
used GCC Release in WSL2 based on a1eba4a plus these changes. Worker
SHA-256 `2c748b9ac3272fce0886d0fe678ed9c040d9ee7acefc15b1adda05d6b8c5bf94`.
Historical control comparisons require compatible floating-point
evaluation. Use the same stored matrices across platforms.

```sh
ref=docs/benchmark/0.1853/de-recovery
(cd "$ref" && sha256sum -c SHA256SUMS)
python3 -B benchmarks/continuous/recovery.py build/bench/benchmarks/benchmark_adaptive \
    build/recovery --jobs 8 --matrices "$ref"
python3 -B benchmarks/continuous/recovery_report.py build/recovery build/recovery
diff -r "$ref" build/recovery
```

[Trials](benchmark/0.1853/de-recovery/runs.csv) report first hits at
1e-2, 1e-4 and 1e-6 (zero for a miss), probe counts, final error,
clipped coordinates and alignment. [Cells](benchmark/0.1853/de-recovery/cells.csv)
give medians, total strict hits and total capped calls to the strict
target (100000 per miss). Wins and losses compare final errors with
the original coordinate crossover on the same initial population.
