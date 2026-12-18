# Adaptive differential evolution (6.4.3)

**JADE and SHADE reached 1e-6 in all 160 cases each.** JADE used
13.4% fewer calls to target on average across the eight equally weighted
task-size combinations. The choice depends on the function. SHADE won
all 80 paired comparisons on Sphere and Ackley. JADE won all 80 on
Rosenbrock and Rastrigin. These are counts of objective calls. Sampling,
ranking and archive maintenance also cost time, which this study excludes.

Use JADE as the first adaptive candidate for further experiments on this
mix. Retain SHADE for comparison and keep the fixed GAUL controls.
The standalone [experimental worker](../benchmarks/continuous/adaptive.c)
does not change the library, public API, benchmark CLI or defaults.

## Protocol

Use the [6.4.2 tasks and bounds](de-parameters-0.1853.md), 10D and 20D,
and 20 new seeds (185370 through 185389). Each of the 11 profiles starts
from the same 100 coordinate vectors per case using GAUL's built-in
generator. Check the initial population digest before comparing profiles.
The random streams diverge after initialization. Clip coordinates, use
one forced crossover coordinate, process generations synchronously and
accept ties. Every trial spends 100000 evaluations including initialization
and 999 full generations. Count the first call reaching each absolute
error threshold. Charge a miss 100000 calls for the strict target.
The comparisons cover 1760 trials and 176 million objective calls per
pass, excluding separate GAUL control replays.

| Profile | Hits at 1e-2 | 1e-4 | 1e-6 | Mean capped calls |
| --- | ---: | ---: | ---: | ---: |
| base (0.8, 0.9) | 53 | 35 | 20 | 95162 |
| grid (0.35, 0.1) | 120 | 120 | 120 | 55217 |
| rosen (0.5, 0.9) | 100 | 100 | 100 | 70578 |
| center (0.5, 0.5) | 100 | 99 | 93 | 69354 |
| jDE | 140 | 126 | 120 | 55360 |
| JADE controller on rand/1 | 120 | 120 | 103 | 68738 |
| SHADE controller on rand/1 | 140 | 140 | 121 | 64140 |
| fixed-top | 120 | 104 | 100 | 54342 |
| fixed-var | 110 | 100 | 100 | 54876 |
| JADE | 160 | 160 | 160 | 38710 |
| SHADE | 160 | 160 | 160 | 44711 |

## What changes the result?

The first seven rows share corrected rand/1/bin. On that donor, jDE
matched the grid winner's strict success count and missed the same
40 Rosenbrock cases. Its median final error on Rosenbrock 10D fell
from 0.0736 to 0.000298. The SHADE controller gained all 20 Rosenbrock
10D hits but lost 19 on Rastrigin 20D relative to grid. The JADE
controller missed 17 Ackley 20D cases in addition to Rosenbrock.

The last four rows share current-to-pbest/1/bin and an archive.
At fixed F=CR=0.5 both donor variants gained seven strict hits over
center. Each missed all 60 cases across Rosenbrock 10D, Rosenbrock 20D
and Rastrigin 20D.
Adding the matching adaptive controller recovered all 60 in each
comparison. These controls separate parameter adaptation from the
combined donor and archive change. They cannot isolate the archive
alone, or attribute the full JADE versus SHADE gap to parameter memory
because the p-best schedules differ too.

Mean capped calls, rounded to the nearest evaluation, per 20 seeds.
JADE and SHADE succeeded on every seed in each row.

| Task | D | grid | jDE | JADE | SHADE |
| --- | ---: | ---: | ---: | ---: | ---: |
| Sphere | 10 | 15057 | 15599 | 12169 | 11112 |
| Sphere | 20 | 30008 | 28655 | 17256 | 16490 |
| Rosenbrock | 10 | 100000 | 100000 | 37154 | 49190 |
| Rosenbrock | 20 | 100000 | 100000 | 64889 | 76821 |
| Rastrigin | 10 | 30216 | 38517 | 38675 | 53368 |
| Rastrigin | 20 | 75969 | 74627 | 77213 | 94048 |
| Ackley | 10 | 31782 | 31217 | 27545 | 24159 |
| Ackley | 20 | 58702 | 54263 | 34777 | 32502 |

On Rosenbrock 20D the fixed rosen profile also missed all 20 targets
(median error 6.54). JADE and SHADE finished at median errors 2.93e-27
and 3.79e-19. On Rastrigin the grid profile still used fewer calls on
average than either complete p-best algorithm at both sizes.

### Proposed parameters over time

Each pair below gives the median across seeds of the generation's mean
proposed F and CR, rounded to three decimals. The measurements include
rejected proposals and continue after target attainment.

| 20D task | Method | 10000 calls | 50000 calls | 100000 calls |
| --- | --- | --- | --- | --- |
| Rosenbrock | JADE | .553 / .496 | .648 / .915 | .522 / .927 |
| Rosenbrock | SHADE | .552 / .516 | .635 / .826 | .538 / .931 |
| Rastrigin | JADE | .766 / .214 | .826 / .089 | .772 / .109 |
| Rastrigin | SHADE | .569 / .459 | .914 / .078 | .747 / .210 |

By mid-run both controllers favor high CR on Rosenbrock and low CR on
Rastrigin. The latter shift comes earlier for JADE. The trajectories
help explain why choosing one fixed CR was difficult in 6.4.2. These
four unshifted functions do not establish a general optimum.

## Implementation choices

- [jDE, Brest et al.](https://doi.org/10.1109/TEVC.2006.872133)
  starts each individual at (0.5, 0.9). Independently refresh F and CR
  with probability 0.1 each using 0.1 + 0.9U and U respectively, with
  independent uniform draws. An accepted child inherits its proposals.
- [JADE, Zhang and Sanderson](https://doi.org/10.1109/TEVC.2009.2014613)
  samples positive Cauchy F capped at one and normal CR clipped to
  [0,1], both with scale 0.1 and initial location 0.5. Smooth successful
  F's Lehmer mean and CR's arithmetic mean with learning rate 0.1.
  Draw p-best uniformly from the top five.
- [SHADE, Tanabe and Fukunaga, 2013](https://www.metahack.org/CEC2013-SHADE.pdf)
  uses the same sampling distributions with a shared random index into
  100 memory pairs initialized at 0.5. Write improvement-weighted
  Lehmer F and arithmetic CR to the next circular slot. Draw p uniformly
  from 2/N to 0.2 per target and round pN to the nearest integer.
- Only strict improvements feed the statistics and archive. Skip memory
  updates on empty success sets. The archive is frozen during mutation.
  Add displaced parents, then delete uniformly at random down to 100.
  Rank ties in population order. The p-best may equal the target.
  The two difference indices exclude the target and each other.
  Fixed-top and fixed-var retain the JADE and SHADE donor schedules,
  respectively. The rand variants omit the archive and p-best entirely.
  The shared clipping rule and tie policy are suite conventions.

## Reproduction

GCC 15.2.0 Release (-O3 -DNDEBUG), WSL2, based on 754d91f with
the 6.4.3 changes. Two passes produced identical tables including
the SHA-256 of every worker output. Each pass also checked 640 fixed
trials against gaul_benchmark for exact initial coordinates, best value
at each completed generation, first hits, budget and repairs.
The replay adds no independent samples.

Release binary SHA-256 digests for the measured build

- benchmark_adaptive `f53ec7c94d221ff4bba43713d2f3019c2d1421115cfd89c21020f943ea2052ad`
- gaul_benchmark `fd717ad6e89c3a9c26ddde3a2f6e15f69308572671a399b5e671d1700b15ebf9`
- libgaul `fa92f9007d97ba51f2db60e9b929374d2e642c4286cae9eddaaa9eefcc951e0d`

The benchmark_adaptive CTest runs all profiles on Rosenbrock at both
sizes for seed 185370. It passed with GCC Release and a separate
ASan/UBSan build, MSVC x86 and x64, and MinGW-w64 x64. These checks
compare each build to its own GAUL worker.

Follow the [build guide](../benchmarks/README.md) to build both workers.
Run from the repository root with a fresh output directory.

```sh
b=build/bench/benchmarks
python3 -B benchmarks/continuous/adaptive.py "$b/benchmark_adaptive" \
    "$b/gaul_benchmark" build/adaptive --jobs 8
ref=docs/benchmark/0.1853/de-adaptive
(cd "$ref" && sha256sum -c SHA256SUMS)
diff -r "$ref" build/adaptive
```

[Trials](benchmark/0.1853/de-adaptive/runs.csv) give first calls (zero
for misses), best error, clipped coordinate counts and parameter means
at generations 1, 99, 499 and 999. The trace hash covers the initial
coordinates, per-generation best, mean proposals, strict improvements
and final counters. [Cells](benchmark/0.1853/de-adaptive/cells.csv)
give medians and totals by task and dimension.
[Totals](benchmark/0.1853/de-adaptive/summary.csv) charge misses in
the cost column. Exact replay applies to this build. Math libraries
and floating-point code generation may differ on other systems.
