# Scaling JADE and SHADE on rotated Rastrigin (6.4.8)

## Main results

**Population size made the largest difference.** With 50 individuals
and central differences, both algorithms reached 1e-6 in every case
by 250000 calls. The latest first hit was at 222365. With 100
individuals all cases needed at most 391349 calls. With 200 the
latest first hit was at 773820. The 50-member profile used fewer
calls to target in all 36 pairings against the 100-member profile.
This sample does not locate the optimum below 50 or establish the
same ranking on other objectives.

The 252 trajectories used 252 million calls, including 1738776
curvature probes. All 72 historical checkpoints matched 6.4.7
exactly in initial hash, first hit and error. The 36 checkpoints
of nine repeated trajectories also matched in every field.

### Population and budget

Strict hits out of 36 per profile across both methods and all three
dimensions. The last column averages the first-hit call over all
cases including the initial population and probes.

| Population | 100k | 250k | 500k | 1000k | Mean calls |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 50 | 12 | 36 | 36 | 36 | 144445 |
| 100 | 0 | 12 | 36 | 36 | 276061 |
| 200 | 0 | 0 | 12 | 36 | 543519 |

Mean first-hit calls by dimension and method (six cases per cell).
All cells use central differences. SHADE had a lower mean in 80D
and 100D at every tested population size. The two methods were
closer in 40D.

| D | JADE 50 | SHADE 50 | JADE 100 | SHADE 100 | JADE 200 | SHADE 200 |
| ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 40 | 79342 | 79059 | 160161 | 163348 | 315098 | 329704 |
| 80 | 174957 | 148175 | 317324 | 282188 | 615434 | 562922 |
| 100 | 204972 | 180165 | 387300 | 346046 | 754780 | 683177 |

### Probe savings at population 100

Hits out of 36, median axis alignment and mean calls capped at one
million. Every profile missed every target at 100000 calls.

| Scheme | 250k | 500k | 1000k | Alignment | Mean capped calls |
| --- | ---: | ---: | ---: | ---: | ---: |
| Central | 12 | 36 | 36 | 0.9999993 | 276061 |
| Directional | 12 | 36 | 36 | 0.9999965 | 270921 |
| Forward, 0.0005 | 0 | 4 | 6 | 0.9618649 | 905618 |
| Forward, 0.000005 | 12 | 36 | 36 | 0.9999838 | 273761 |
| Known axes | 12 | 36 | 36 | 1 | 263908 |

Directional differences saved 49.5% of the 100D probes and reduced
mean total calls by 1.9% across dimensions. They won 26 of 36 pairs.
The smaller forward step saved 74.2% of the 100D probes and won 28
pairs, yet the overall mean fell by only 0.8%. Its mean in 80D rose
from 299756 to 306843 calls. The larger forward step missed every
80D and 100D target. Reducing the number of probes does not guarantee
a proportional reduction in search cost.

## Follow-up at population 50

After observing the population effect, test the two promising cheaper
schemes with 50 members on one new rotation per size (index 12) and
three fresh seeds (185519 to 185521). The [54 follow-up trajectories](benchmark/0.1853/de-scaling/followup.csv)
are separate from the main comparison. All three profiles reached 18/18
by 250000 calls. The table gives mean first-hit calls by dimension
across JADE and SHADE. The final column is the latest first hit across
all 18 cases per profile.

| Scheme | 40D | 80D | 100D | Latest hit |
| --- | ---: | ---: | ---: | ---: |
| Central | 81392 | 152168 | 194498 | 215295 |
| Directional | 79043 | 146010 | 183670 | 198684 |
| Forward, 0.000005 | 77975 | 143493 | 185044 | 221909 |

For further work on noiseless rotated Rastrigin, start with 50 members,
directional differences and 250000 calls. The directional scheme had
the lowest mean in 100D and the lowest worst-case call count in this
small sample. The small forward step had the lowest overall mean
(135504 versus 136241 for directional and 142686 for central).
Its minimum alignment fell to 0.9900 versus 0.9998 for directional.
The [follow-up cells](benchmark/0.1853/de-scaling/followup-cells.csv)
use central50 as the paired control. Noise, other tasks and smaller
populations remain untested here.

## Protocol

Use the [6.4.7](de-robustness-0.1853.md) Rastrigin matrices 10 and 11,
seeds 185516 through 185518, 40D, 80D and 100D. Cross the two methods
with seven profiles. Run each trajectory once to one million calls and
record best error and first hit at 100000, 250000, 500000 and 1000000
calls. Include population initialization and every probe. Capture
checkpoints inside generations if needed. Do not stop on success.
The four observations on a trajectory are nested. The comparison has
six rotation-seed pairs per method, profile and dimension. These are
small, paired samples using the same seeds across rotations.

All profiles use the built-in generator with no noise or restarts.
The three central profiles use 50, 100 or 200 individuals. Match archive
capacity to population size. JADE draws from the best 5%, rounding
half up (3, 5 or 10). SHADE draws the elite count by rounding a uniform
draw between 2 and 20% of the population. Keep the SHADE memory at 100
entries. Verify identical first 50 points across population sizes and
full initial hashes within a size. Larger populations extend the same
random sequence. The best starting anchor and subsequent random draws
can change with size.

For the cost comparison hold the population at 100. Fit once at the
best initial point adjusted inside the box as in 6.4.7. Reuse the
same Jacobi solver and projected binomial crossover. All estimates
use two central samples per coordinate and one center evaluation.
The extra calls per unordered coordinate pair distinguish them.

- **Central** uses four corners for the mixed second difference.
- **Directional** uses two opposite corners and subtracts the two
  diagonal second differences, then halves the result.
- **Forward** uses one positive corner and the cached positive axis
  samples. In units of h², the mixed entry is
  f(x+h eᵢ+h eⱼ) − f(x+h eᵢ) − f(x+h eⱼ) + f(x).
  Test step fractions 0.0005 and 0.000005 of the box width. All other
  estimates use 0.0005. The smaller step targets first-order truncation
  error but can amplify rounding and observation noise.
- **Known** uses the actual rotation with no probes. It is an
  information-privileged diagnostic, excluded from method selection.

| Scheme | Probe count | 40D | 80D | 100D |
| --- | --- | ---: | ---: | ---: |
| Central | 2D² + 1 | 3201 | 12801 | 20001 |
| Directional | D² + D + 1 | 1641 | 6481 | 10101 |
| Forward | 2D + D(D−1)/2 + 1 | 861 | 3321 | 5151 |

In 100D the central fit consumes 8.00% of a 250000-call budget and
2.00% of a million. Forward differences reduce these shares to
2.06% and 0.52%. All three schemes remain quadratic in dimension.
These are objective call savings. The study does not compare wall time.

## Numerical regression

During the first attempt, SHADE in 40D with 50 individuals, rotation
10, seed 185516 and central differences reached zero, then failed
during continued search. At call 599801 the generation's accumulated
gain was about 9.88e-324. The weighted denominator for the Lehmer mean
rounded to zero even though the total gain remained positive. A NaN
weight reached a proposal at call 599814. The experimental controller
now keeps its memory unchanged if the total weight is subnormal or
either weighted F moment vanishes. The regression test runs the
original case through one million calls. Only the restarted experiment
with the fix is included here.

## Reproduction

The measured GCC Release worker in WSL2 was built from bad6a96
with the study changes. Its SHA-256 was
`14ec54462ef97ec557a2ff151d6189aac9ab4616b346d9d0e7f9a8b65f7363da`.
All nine GCC benchmark tests passed. The basis and robustness checks
also passed with ASan/UBSan, MSVC x86 and x64, and MinGW-w64 x64.
These checks cover the new stencil on a known quadratic, prefix
pairing, budget accounting and the long SHADE regression.

Build the [benchmark targets](../benchmarks/README.md) in Release mode.
The fixed-budget worker runs one trial per process. Use a fresh output
directory. The driver checks historical controls, so use a compatible
floating-point build for exact replay.

```sh
ref=docs/benchmark/0.1853/de-scaling
(cd "$ref" && sha256sum -c SHA256SUMS)
python3 -B benchmarks/continuous/scaling.py build/bench/benchmarks/benchmark_robustness \
    build/scaling --jobs 8
python3 -B benchmarks/continuous/scaling.py build/bench/benchmarks/benchmark_robustness \
    build/follow --jobs 8 --followup --matrices "$ref"
python3 -B benchmarks/continuous/scaling_report.py build/scaling build/scaling --followup build/follow
cmp "$ref/SHA256SUMS" build/scaling/SHA256SUMS
```

[Checkpoints](benchmark/0.1853/de-scaling/runs.csv) record the initial
hash, shared prefix hash, budget, probe and proposal counts, first hit
at 1e-6 (zero for a miss), best error and alignment as defined in
[6.4.6](de-recovery-0.1853.md). [Cells](benchmark/0.1853/de-scaling/cells.csv)
charge a miss the entire checkpoint budget. Wins and losses compare
these capped costs to central100 within each pair. Ties count toward
neither side. The underlying rotations remain in the checksummed
[6.4.7 data](benchmark/0.1853/de-robustness/SHA256SUMS).
