# Benchmark Suite CI and portability

Step 6.7 covers the eleven v1 tasks. The separate core performance
studies have their own matrices and hardware requirements. See the
[statistics guide](benchmark-statistics-0.1853.md) for seed selection,
metrics and exclusion rules.

## When the profiles run

| Profile | Trigger | Cost and coverage |
| --- | --- | --- |
| Smoke | Every branch push and pull request via Build and test and ASan and UBSan, also manual | 25 trials with seed 185300 at 1000 calls and minimum sizes |
| Regression | Manual and required by Release candidates before packaging | 410 trials at 100000 calls, extreme sizes, seeds 185310 through 185319 |
| Research | Manual | 7300 trials at 100000 calls across all sizes, seeds 185400 through 185499 |

Choose a ref and profile in [Benchmark Suite](../.github/workflows/benchmarks.yml).
The manual Linux job builds the GCC Release worker, checks analytical
fixtures, executes the selected schedule serially and saves compact
inputs, a statistical report, portability.json and a checksummed raw
archive. Regression also runs an independent MinGW-w64 replay of the
84 integer controls. The release workflow waits for both jobs. Research
runs on demand to avoid consuming hosted runner time on routine pushes.
The profile has no frozen outcome control. It checks accounting, input
integrity, status and real scores. Do not rank machine speeds across jobs.

The regular CTest case `benchmark_statistics` reuses its Smoke trials
for portability checks. The five Release platforms are GCC and Clang
on Linux and MSVC x86, MSVC x64 and MinGW-w64 x64 on Windows.
Clang Debug adds address, leak and undefined-behavior checks on Linux.
The driver also builds C and C++ clients against the installed package,
including [individual public headers](../tests/consumer/headers.cmake)
included twice, and tests population save and resume. Download the
reports artifact for `reports/benchmarks.xml`, `reports/consumer.xml`
and `build/reports/benchmark-smoke.json`.

## Control data and interpretation

The [Smoke](benchmark/0.1853/portable/smoke.csv) and
[Regression](benchmark/0.1853/portable/regression.csv) controls use
commit `0adcf1db1afe3be628cce4b05f8f687818320d26`, GCC 15.2 Release
on x86-64 Linux under WSL. Each row identifies the configuration,
instance, seed, status, calls and initial population. Produce a new
candidate in a separate directory and investigate any difference before
changing a reference. CI never rewrites these files.

- For OneMax, LeadingOnes, Royal Road and Trap-5, compare status, calls,
  best score, error, first hit and the exact SHA-256 of trace.csv.
  The trace covers all recorded events, incumbent genomes, population
  digests and RNG stream digests. Wall time and memory use live outside
  the trace. All 84 checks must match without rounding.
- For real tasks recompute each changed incumbent score from the stored
  round-trip coordinates, using Python binary64 and `math.fsum`.
  Enforce bounds before comparing scores. Use the table below for the
  same point. Tiny numerical differences may alter later selection.
  Pair final errors only for matching configuration, seed and initial
  population digest. For ZDT compare archive and survivor HV and IGD
  separately at the same budget.
- Positive paired gains in portability.json favor the candidate. A single
  Smoke pair has no confidence interval. Regression uses 10000 paired
  bootstrap samples with seed 185301. Statistically interesting changes
  require independent confirmation. The CI gates cover deterministic
  checks, budgets and integrity. Existing exact historical comparisons,
  including Simplex, S-Lang and PSO coordinates, are unchanged.
- Only native `pareto_set` may stop for population capacity in Regression
  or Research. Require a normal worker exit, resident usage below 1 GiB,
  the last completed generation at the actual call count, and a peak
  of 9999 or 10000 live individuals. A crossover requests two slots.
  Preserve these diagnostics, exclude them from fixed-cost comparisons
  and fail all other incomplete outcomes.

## Numerical checks

For each real incumbent require
`abs(recorded - recomputed) <= absolute + relative * abs(recomputed)`.
The following tolerances are for binary64 with at most 20 coordinates.
They are conservative engineering allowances for the tested formulas.
They never change first-hit thresholds, originally recorded scores or
the handling of ties.

| Objective | Absolute | Relative | Source of rounding |
| --- | ---: | ---: | --- |
| Sphere | 1e-320 | 8e-15 | At most 20 nonnegative squares. Allow accumulation rounding against the compensated sum and a subnormal floor near zero. |
| Rosenbrock | 1e-13 | 5e-13 | Squaring a difference after subtracting nearly equal terms can amplify changes in the product. The factor 100 and accumulation over 19 adjacent pairs justify extra allowance. |
| Rastrigin | 1e-12 | 1e-14 | Two equivalent summation orders subtract cosine terms of total magnitude up to 200 near the minimum. The absolute term covers cancellation and differences in libm. |
| Ackley | 5e-14 | 1e-14 | The independent formula cancels terms near 20 and e. The C worker groups the exponential differences before adding them. |

The separate C analytical fixtures retain the existing
`1e-12 * (1 + abs(expected))` ceiling. For ZDT1 and ZDT2 they exercise
the square root and quadratic forms at fixed inputs. ZDT3 adds the
sine term and possible cancellation. The bound covers summing 29 tail
coordinates, division by g in [1,10] and the transcendental calls.
Endpoint checks at zero first coordinate remain exact. The two-objective
trace stores objective pairs, so the real-genome audit applies only to
the four scalar real functions.

## Local reproduction

Use [the build instructions](../benchmarks/README.md) and fresh output
paths. On Windows the worker is next to gaul.dll in the build root.

```sh
worker=build/bench/benchmarks/gaul_benchmark
python3 -B benchmarks/series.py "$worker" build/raw --profile regression
python3 -B benchmarks/compact.py build/raw build/input
python3 -B benchmarks/report.py build/input build/output
python3 -B benchmarks/portability.py check build/raw build/input build/portability.json
python3 -B benchmarks/portability.py binary "$worker" build/replay
```

## Local validation

The GCC control series took 517.67 seconds including CLI analysis.
Of 410 trials, 380 reached 100000 calls. The other 30 were native
Pareto capacity stops on ZDT1 through ZDT3, with seven peaks at 9999
and 23 at 10000. These runs remain available for diagnosis.
The control audit is a consistency check on that series. The other
four Release builds independently replayed the integer trials.

| Build | Smoke statistics test (seconds) | Identical integer traces | Benchmark tests | Installed tests |
| --- | ---: | ---: | ---: | ---: |
| Linux GCC 15.2 | 10.89 | 84 controls | 14/14 | 50/50 |
| Linux Clang | 9.39 | 84/84 | 14/14 | 50/50 |
| Windows MSVC x86 | 21.50 | 84/84 | 14/14 | 50/50 |
| Windows MSVC x64 | 21.36 | 84/84 | 14/14 | 50/50 |
| Windows MinGW-w64 x64 | 17.70 | 84/84 | 14/14 | 50/50 |

These timings include the statistics and negative tests in the same
CTest case. They are local observations with concurrent builds.
The Linux core matrix had five expected skips in 60 checks and the
Windows matrix had nine in 56. No core check failed.
Clang Debug with ASan, leak detection and UBSan passed all 14 benchmark
and 50 installed tests. It also passed the sort contract, three PSO
checks and 17 survival checks. Its Smoke statistics test took 9.90 s.

| GCC Regression objective | Incumbents checked | Maximum share of tolerance |
| --- | ---: | ---: |
| Sphere | 30778 | 7.60% |
| Rosenbrock | 22315 | 0.12% |
| Rastrigin | 17122 | 10.12% |
| Ackley | 13880 | 7.11% |

The local control archive contains the raw Smoke and Regression data,
compact input and statistical output. All 437 internal checksum lists
were verified. SHA-256 of `control.tar.gz` is
`06ba3d645e60ef45cd322e1e5a7df800c82c81ca997a948351e4f240bbd4b106`.
Only the two CSV controls from this portability run are tracked in Git.
Stage 6.7 checked Research coverage. The separate
[acceptance run](benchmark-acceptance-0.1853.md) executes all 7300 trials.
