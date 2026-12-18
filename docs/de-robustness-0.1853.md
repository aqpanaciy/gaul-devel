# Robustness of crossover basis recovery (6.4.7)

**Keep the single initial Hessian with step 0.0005 of the box width
as the experimental starting point for smooth, low-noise rotated
Rastrigin.** Repeated fitting helped Rosenbrock but hurt Rastrigin.
The tested automatic selector lost too many Rastrigin hits to recommend
as a default. Above 20D, high alignment alone did not recover convergence
at the fixed budget. These comparisons leave the library API unchanged.

## Results

The 1176 distinct fixed trials used 117.6 million calls including
2152584 curvature probes. All 288 overlapping controls matched 6.4.6.
The timed series is separate. Hit counts use the true error of the
selected point, with threshold 1e-6. Counts combine JADE and SHADE.
Each pair of methods shares an initial population and each rotation
reuses the same seeds. These are descriptive results for the tested
cases. The different methods and orientations are not independent
replications of a single problem.

### 1 and 2. Difference steps and observation noise

Rotated Rastrigin 20D hits out of 24. Columns are fractions of the
search interval. Rows are noise standard deviations.

| Noise | 0.00005 | 0.0005 | 0.002 | 0.01 |
| ---: | ---: | ---: | ---: | ---: |
| 0 | 24 | 24 | 22 | 0 |
| 1e-8 | 21 | 24 | 22 | 0 |
| 1e-6 | 0 | 3 | 3 | 0 |
| 1e-4 | 0 | 0 | 0 | 0 |

At noise 1e-6 and step 0.0005, 14 trials visited the target but only
three returned a qualifying point. At step 0.002 those counts were 16
and three. This separates failure to retain a good candidate from
failure to visit one. At noise 1e-4 the median error at step 0.002
was 0.000793 versus 11.27 at 0.0005. The larger step improved the
result at this noise level without reaching the strict target.
Small steps shrink the second differences relative to noise. The
largest step also failed without noise, consistent with finite-step
bias on an oscillatory objective.

### 3. Scaling under 100000 calls

Median final errors on two new Rastrigin rotations, 12 trials per
method of choosing a frame and dimension. The score is the median
alignment of the estimated Hessian eigenvectors.

| D | Probes | Score | Axes | Hessian | Known |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 20 | 801 | 0.99999705 | 14.24 | 4.25e-8 | 1.27e-8 |
| 40 | 3201 | 0.99999958 | 84.12 | 2.90 | 1.96 |
| 80 | 12801 | 0.99999912 | 295.5 | 109.3 | 89.93 |
| 100 | 20001 | 0.99999768 | 423.0 | 225.2 | 158.0 |

At 20D both Hessian and known axes reached 12/12. At 40D through
100D all three profiles missed every strict target. In 100D the
Hessian leaves 79899 DE proposals after seeding. The known-frame
control also failed with 99900 proposals. Probe overhead alone
cannot account for these misses. The study does not establish a
sufficient budget for larger dimensions.

### 4 and 5. Updating the frame and choosing it online

Strict hits per 24 rotated 20D cases with no noise.

| Policy | Rastrigin | Rosenbrock | Ellipsoid |
| --- | ---: | ---: | ---: |
| Axes | 0 | 18 | 8 |
| Covariance | 0 | 24 | 24 |
| Single Hessian | 24 | 24 | 24 |
| Refit every 200 generations | 8 | 24 | 24 |
| Refit every 100 generations | 0 | 24 | 24 |
| Automatic | 0 | 24 | 24 |

On Rastrigin, median final alignment fell from nearly one to 0.198
and 0.187 with five and ten fits respectively. Local curvatures can
become nearly equal near the optimum, making axes harder to identify.
The schedules also spent 4005 and 8010 probes. These effects were
not isolated. On Rosenbrock the mean calls to target fell from 69899
with one fit to 65751 with a 200-generation interval and 66050 with
a 100-generation interval. On Ellipsoid the single fit needed 26869
calls on average, fewer than either periodic schedule.

The selector allocated 53.8% of Rastrigin proposals to the Hessian
and 75.2% of Rosenbrock proposals to covariance. Its median rotated
Rastrigin error was 0.000542, versus 6.20e-9 with the single Hessian.
On identity Rastrigin, original axes and the single Hessian each
reached 8/8, versus 4/8 with automatic selection. At noise 1e-6 the
automatic policy missed all 24 rotated Rastrigin targets. Success
frequency did not reliably identify the most useful frame here.

### 6. Equal wall time

At 150 ms, hits out of eight paired cases per function, after taking
the middle repeat. The last column reports median Rastrigin error.

| Policy | Rastrigin | Rosenbrock | Ellipsoid | Rastrigin error |
| --- | ---: | ---: | ---: | ---: |
| Axes | 0 | 4 | 2 | 24.41 |
| Covariance | 0 | 0 | 8 | 27.92 |
| Single Hessian | 0 | 4 | 8 | 0.0427 |
| Refit every 200 | 0 | 8 | 8 | 0.0484 |
| Automatic | 0 | 1 | 8 | 7.27 |

The single Hessian completed a median of 68201 calls on Rastrigin,
versus 70150 for axes and 57100 for covariance. It produced the
lowest median error at this deadline. On Rosenbrock two of the eight
periodic cases changed hit status between repeats, so the 8/8 result
depends on the aggregation rule. No timed Rastrigin case changed hit
status. These small timing samples do not predict other hardware.

## Design

The [wide worker](../benchmarks/continuous/robustness.c) shares the
[DE operators](../benchmarks/continuous/adaptive.h), central differences
and Jacobi solver with [6.4.6](de-recovery-0.1853.md). Only this executable
enables 40D, 80D and 100D. Keep the public API, GAUL defaults and standard
suite task dimensions unchanged. Use JADE and SHADE, population 100,
no restarts, clipping and the built-in generator. Each process runs
one trial. The controls compare exact initial hashes, final errors and
first hits with the matching 20D cases from 6.4.6.

Fixed trials stop at exactly 100000 calls, including the initial
population and every curvature probe. A one-point Hessian needs
2D² + 1 calls. Fit at the best observed parent, moving the anchor at
least two difference steps inside the box. All observations compete for
the reported incumbent, including probes. Probes never enter the
population. The alignment diagnostic uses the final fitted frame and
the sign- and permutation-invariant score from 6.4.6. Hidden axes are
available only for scoring and the explicitly labeled known control.

### Step and noise

Cross step fractions 0.00005, 0.0005, 0.002 and 0.01 of box width with
additive Gaussian noise of standard deviation 0, 1e-8, 1e-6 and 1e-4.
Use rotated Rastrigin 20D, rotations 1 through 3 and seeds 185390
through 185393. Each cell has 12 cases per method. Noise is in absolute
objective units. A separate xorshift32 stream seeded with seed XOR
0x9e3779b9 and a Box-Muller transform supplies one perturbation per
call. The sequence is paired by call index and does not advance the
optimizer's stream. No averaging or re-evaluation is used.

The optimizer sees only perturbed values for selection, probes, ranking,
success and incumbent updates. Count success when the noiseless error
of the point with the lowest observation is at most 1e-6. Separately
report whether any visited point met that target. The experiment
records the underlying value when generating an observation. It uses
no extra validation calls.

### Scaling

Cross 20D, 40D, 80D and 100D with rotation indices 10 and 11 and three
new seeds 185516 through 185518 on Rastrigin. Compare original axes,
the default single Hessian and the diagnostic known frame. Hold the
population and budget fixed. These measurements test the effect of
a fixed resource limit. They do not tune the population for each size.

### Periodic fitting and automatic selection

Use Rastrigin, Ellipsoid and Rosenbrock 20D, identity and rotations 1
through 3, seeds 185390 through 185393. Compare original axes, covariance
updated every ten generations, a Hessian fitted once, refitting every
100 or 200 generations and an online selector. Use step 0.0005 and no
noise. Also run the same rotated Rastrigin policies at noise 1e-6,
excluding the 100-generation schedule. Overlapping trials appear once.

The selector fits a single Hessian and updates population covariance
every ten generations. For each proposal draw a frame with probability
proportional to exp(8 times its estimated success rate). Initialize
the three rates at zero. Blend in each generation's fraction of strict
improvements with weight 0.2 for each frame used. The policy sees
neither the task label nor the alignment score. It pays the cost of
both estimates. A periodic fit is skipped if its stencil would leave
no calls for a proposal.

### Equal wall time

Pin a single sequential worker to CPU 4 on the WSL2 host, Xeon X5675,
GCC Release. Warm up once per method. Use rotations 1 and 2, seeds
185390 and 185391, both methods and all three tasks at 20D. Run all
policies except refitting every 100 generations, with no noise.
Shuffle cases and policy order using a separate stream seeded at 647.
Three passes of 120 runs each give 360 measurements.

Charge seeding, initialization, all fits, objective calls and population
updates. Exclude process startup, matrix loading, formatting and I/O.
Keep the last completed generation at or before 150 ms of monotonic
wall time. The worker finishes the crossing generation to detect the
deadline and discards it. It can pass 100000 calls in this series.
Use the middle call count of three repeats and its corresponding error.
A mixed outcome means the three hit indicators disagree. The measurements
describe this machine and build, including the wide worker's larger buffers.

## Reproduction

The measured GCC 15.2.0 Release worker was built from 6e83e71 with
these changes. Its SHA-256 was
`78339ab5bd10a85193945c7299d68e6bc6c392f720e6bc859d525134b48e1c33`.
All 306 fixed trials for seeds 185390 and 185516 reproduced exactly.
All nine GCC benchmark tests passed. The robustness test also passed
with ASan/UBSan, MSVC x86 and x64, and MinGW-w64 x64. These tests
cover the probe budget, noisy replay, all three choices in the
automatic policy, a timed run and a full 100D trial.

Build using the [guide](../benchmarks/README.md). Run from the repository
root with a fresh directory. On Linux choose an available logical CPU.
The driver restores the original affinity before the parallel fixed trials.
Use the stored rotations to avoid platform differences in matrix generation.

```sh
ref=docs/benchmark/0.1853/de-robustness
(cd "$ref" && sha256sum -c SHA256SUMS)
OMP_NUM_THREADS=1 python3 -B benchmarks/continuous/robustness.py \
    build/bench/benchmarks/benchmark_robustness build/robust --cpu 4 --jobs 8 --matrices "$ref"
python3 -B benchmarks/continuous/robustness_report.py build/robust build/robust
cmp "$ref/runs.csv" build/robust/runs.csv
python3 -B benchmarks/continuous/robustness_report.py "$ref" build/recomputed
cmp "$ref/SHA256SUMS" build/recomputed/SHA256SUMS
```

[Fixed runs](benchmark/0.1853/de-robustness/runs.csv) and
[timings](benchmark/0.1853/de-robustness/timing.csv) record the true
error of the selected point, best visited value, first true hit (zero
for a miss), calls, fits and probe counts. The axes, eigen and other
columns count proposals using original coordinates, covariance and
Hessian respectively. For the known control, other counts true-frame
proposals. Seconds is zero in fixed runs. See the [fixed cells](benchmark/0.1853/de-robustness/cells.csv)
and [deadline cells](benchmark/0.1853/de-robustness/deadlines.csv).
New timing runs will vary.
