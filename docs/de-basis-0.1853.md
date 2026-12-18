# Adaptive DE crossover frames and partial restarts (6.4.5)

**Keep covariance crossover as an experimental option for coupled
smooth objectives.** Both the fixed eigenframe policy and adaptive
switching recovered every missed rotated Rosenbrock and Ellipsoid
target in this test. On rotated Rastrigin, local restarts often
reduced the residual error but no black-box configuration reached
1e-6. Preserve the existing default. Forcing covariance crossover also
lost all 32 strict successes on axis-aligned Rastrigin.

## Results

The study used 4512 trials and 451.2 million objective calls. All 384
historical controls matched the initial population hashes, final errors
and first strict hits of 6.4.4. Each table below compares methods at
100000 calls including initialization and every replacement.

### Rotated smooth functions

Strict hits per 24 cases without restarts. All corresponding 10D
cells reached 24/24. Neither restart policy changed these hit counts.

| 20D task | Method | Axes | Eigen | Switch |
| --- | --- | ---: | ---: | ---: |
| Rosenbrock | JADE | 24 | 24 | 24 |
| Rosenbrock | SHADE | 8 | 24 | 24 |
| Ellipsoid | JADE | 13 | 24 | 24 |
| Ellipsoid | SHADE | 2 | 24 | 24 |

Across both sizes and methods the switching policy used the covariance
frame for 86.5% of Ellipsoid proposals and 68.8% of Rosenbrock proposals
on average. On rotated Rastrigin it used that frame for only 50.8%.
These fractions describe proposals without restarts. Success frequency
alone provided little preference between frames on the multimodal task.

### Rotated Rastrigin

Median final errors on **fresh rotations and seeds**, 24 trials per
column and policy. Paired wins count lower final error than axes with
no restart across the 96 cases in each row.

| Frame | Restart | JADE 10D | SHADE 10D | JADE 20D | SHADE 20D | Wins |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Axes | None | 3.76 | 3.19 | 18.1 | 14.3 | 0 |
| Axes | Box | 5.58 | 3.78 | 28.1 | 17.7 | 14 |
| Axes | Local | 3.53 | 2.38 | 16.2 | 13.5 | 56 |
| Eigen | None | 3.39 | 3.07 | 17.7 | 14.9 | 54 |
| Eigen | Box | 5.26 | 4.21 | 24.9 | 19.1 | 18 |
| Eigen | Local | 3.19 | 2.30 | 16.5 | 11.9 | 66 |
| Switch | None | 3.68 | 3.16 | 18.4 | 14.2 | 50 |
| Switch | Box | 5.68 | 3.80 | 26.0 | 19.7 | 12 |
| Switch | Local | 3.49 | 2.22 | 18.2 | 13.3 | 61 |

Eigen plus local restart won 67/96 comparisons on the original
rotations and 66/96 on the fresh set. Switching plus local restarts
won 71/96 and 61/96 respectively. The ordering changed. On fresh
JADE 20D cases the original axes with local restart actually had the
lowest median. No single combination led every column.

To separate the restart effect, compare each restart policy to the
same frame without restarts. Across the two rotated blocks and three
frames, local restarts improved 364 of 576 paired results, worsened
204 and tied 8. Uniform restarts improved 58, worsened 511 and tied 7.
Both policies triggered in 569 cases. The local policy used 3055 restart
events and the uniform policy used 4365. Large fresh samples can consume
budget without retaining progress. These comparisons cover only the
tested trigger, radius and replacement fraction.

All nine practical combinations missed every rotated Rastrigin target
(0/192 per combination). With the exact objective axes, both methods
solved every case (192/192). The diagnostic shows the potential of
aligned crossover. The current population covariance did not provide
an equally effective frame. On the identity control, with restarts off,
the original axes scored 32/32, eigen 0/32 and switching 24/32. The
eight switching failures were all SHADE 20D. A useful next test would
compare axis estimates from local objective differences against the
population covariance, charging all probes to the same budget.

## Protocol

Retain the complete JADE and SHADE profiles from the [rotation
study](de-rotation-0.1853.md), population 100, built-in PRNG, clipping,
archive and 100000 calls including initialization. The first strict
hit (absolute error at most 1e-6) never ends a trial. The suite runs
independent sequential processes concurrently. Compare objective calls
only. A covariance update and a projection add computational work.

Cross all three crossover frames with all three restart policies. The
initial 10D and 20D cases use the identity and the three checksummed
rotations from 6.4.4, seeds 185390 through 185397, on Rastrigin,
Rosenbrock and Ellipsoid. For Rastrigin also run every configuration
on three new rotations (indices 4 through 6) crossed with eight new
seeds 185500 through 185507. Keep these results separate. Each rotated
cell contains 24 paired cases, sharing seeds across rotations.

- **axes** uses the original binomial crossover. One coordinate is
  forced and each other coordinate follows the sampled CR.
- **eigen** computes the population covariance directions before the
  first generation and every ten generations thereafter. The
  [Jacobi solver](../benchmarks/continuous/basis.c) normalizes the
  centered scatter matrix by its trace. It falls back to the identity
  for zero scatter. A masked step is the sum of projections of donor
  minus parent onto selected eigenvectors. Add it to the parent, then
  clip in search coordinates. Mutation and ranking stay unchanged.
- **switch** chooses between eigen and axes per trial vector. Track
  separate strict improvement rates initialized at 0.5. For each
  frame used in the generation, blend the new success fraction with
  weight 0.2. The next probability of eigen is
  0.1 + 0.8 (eigen_rate + 0.01) / (eigen_rate + axes_rate + 0.02).
  This leaves room to explore both frames. The extra draws change
  subsequent random streams.
- **known** is a diagnostic on rotated Rastrigin only, without restarts.
  Project onto the rows of the actual objective rotation. This uses
  privileged information unavailable to a black-box optimizer. Exclude
  it from recommendations. The other modes see only points and scores.

**none** keeps normal selection. After 50 complete generations without
strict improvement of the best and before the first strict hit, **box**
resamples the worst 50 individuals uniformly within bounds. **local**
instead samples independent Gaussian perturbations around the current
best with standard deviation 5% of each coordinate range. The 50 new
points replace the corresponding DE proposals and are accepted directly.
They use 50 of the generation's 100 calls. Keep the elite, archive,
controller memory and frame schedule. Restart samples never update the
success statistics or archive. Reset the stagnation counter on a restart
or a new best.

## Reproduction

Use the [build guide](../benchmarks/README.md). Measurements used a
GCC Release build on WSL2 based on b595331 with the study changes.
Worker SHA-256 `afac44e7cb2862e626ecede170196672b4319eca453220d9f3d54b24e9cf0cfb`.
Replaying the historical fixed-budget controls requires compatible
floating-point evaluation. Other builds can run the numerical and
within-build replay tests independently.

Repeating every configuration for seeds 185390 and 185500 reproduced
all 564 selected trial rows exactly. All eight GCC benchmark tests
passed. The two basis tests also passed with ASan/UBSan, MSVC x86
and x64, and MinGW-w64 x64. These checks cover a translated rank-deficient
cloud, projection and reconstruction, zero scatter and deterministic
replay of crossover and restart choices.

```sh
ref=docs/benchmark/0.1853/de-basis
(cd "$ref" && sha256sum -c SHA256SUMS)
python3 -B benchmarks/continuous/basis.py build/bench/benchmarks/benchmark_adaptive \
    build/basis --jobs 8 --matrices "$ref"
python3 -B benchmarks/continuous/basis_report.py build/basis build/basis
diff -r "$ref" build/basis
```

[Runs](benchmark/0.1853/de-basis/runs.csv) give first hits at 1e-2,
1e-4 and 1e-6 (zero for a miss), best final error, restart events,
projected proposals and clipped coordinates. [Cells](benchmark/0.1853/de-basis/cells.csv)
give paired lower/higher error counts against axes without restarts.
Restart comparisons use the same frame without restarts. Ties are
omitted from both counts. Active counts trials with at least one restart.
The projected fraction excludes initialization and restart samples.
