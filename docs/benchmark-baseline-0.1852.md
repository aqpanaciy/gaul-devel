# GAUL 0.1852 example baseline

This is a pre-release measurement of `2783a1c8da115827f1c3c45b9e2c6bd66187a0d6`.
Use [the protocol](benchmark-suite.md) for new tasks. Keep the
[legacy-pilot-v1 settings](../tests/benchmark/config.json) separate.
The pilot covers 12 example programs, 43 primary configurations and
three diagnostic configurations. No library, example or golden file
changes are required. Recheck the revision before accepting a release.

## What was measured

One warm-up (185199), then one sequential process for each seed
185200 through 185209 per configuration. The configuration hash in the
[manifest](benchmark/0.1852/manifest.json) was recorded before measurement.
All use the built-in generator except the explicit MT19937 OneMax client.
Other historical clients call global random functions. A different stream
would require different operators. LeadingOnes, Trap5, simple Royal Road,
Sphere, Rosenbrock, Rastrigin, Ackley and ZDT1-3 lack equivalent historical
clients in this matrix. Earlier research on PSO and other solvers used
different protocols. ACO needs a graph instance. Only compare matching
objective versions, settings, costs and stopping rules in 0.1853.

The [driver](../tests/benchmark/pilot.py) instruments temporary copies.
It changes the seed and wraps the evaluator. It counts every evaluation
including initialization and rejected moves. A hit records the first
qualifying call and does not stop the solver. The trace retains the first
best genome on ties, every improvement, every 1000th call and the last
call. The archived best may differ from the final survivor. Use the
observed best for final error. Zero in a hit column means no hit, an
empty field means unavailable. Status precedence is nonfinite, target,
budget (next evaluation refused at 100000), limit (native stop).
At interruption there is no final population sample. Otherwise size
is the actual GAUL container size. Diversity is the mean over unordered
pairs of normalized Hamming distance including gaps or RMS coordinate
distance divided by the initialization width 2. Single-solution methods
have no diversity estimate. No per-generation state or memory counters
are inferred from calls.

## Results

See [individual trials](benchmark/0.1852/runs.csv) and
[statistics](benchmark/0.1852/summary.csv). ERT is in objective calls.
Each row below represents ten seeds.

| Configuration | Hits | Median error | ERT |
| --- | ---: | ---: | ---: |
| OneMax built-in | 10 | 0 | 2975.4 |
| OneMax MT19937 | 10 | 0 | 3402.3 |
| Royal Road | 1 | 3.70 | 894723 |
| Royal Road packed | 1 | 3.44 | 893638 |
| Royal Road mutation demo | 2 | 3.42 | 407203 |
| Royal Road steady state | 0 | 7.13 | unavailable |
| Polynomial Simplex | 7 | 1.738e-7 | 2158.43 |
| Polynomial steepest descent | 10 | 6.990e-8 | 414.4 |
| Polynomial GA range control | 0 | 4.362e-4 | unavailable |
| Polynomial MOGA range control | 0 | 7.551e-4 | unavailable |
| Polynomial SA range control | 0 | 1.848e-4 | unavailable |

- OneMax maximizes the count of ones in 64 bits. Both clients used
  19100 calls per seed. Even 10/10 has a 95% Wilson interval of
  72.25% to 100%. These observations establish no winner or CI threshold.
- Historical Royal Road maximizes a hierarchical score on 16 blocks of
  8 bits with 7 gap bits each. For u ones, add 0.02u up to four,
  subtract 0.02(u-4) for five through seven, and add zero for eight.
  Count complete blocks, then recursively combine adjacent complete
  pairs. At each level with k positive completions add 1+0.3(k-1).
  The optimum is 12.8. The generational clients used 97612 calls each.
  Steady state hit the cap. ERT can exceed a single run's budget.
- Polynomial maximizes the negative of
  `abs(a-.75)+(b-.95)^2+abs(c-.23)^3+(d-.71)^4`.
  Initial samples use [0,2). Target cost is at most 1e-6.
  Steepest descent also uses analytical gradients, counted separately.
  MOGA records scalar progress in the first block with four objectives
  and PARENTS_SURVIVE. The repeated block advances the same stream.
  No Pareto quality is inferred.
- DE uses 32 independently seeded strategy rows instead of continuing
  the stream between strategies. Each used 2040 calls. Of 320 trials,
  320 reached 1e-2, 228 reached 1e-4 and 93 reached 1e-6. Rows 00, 02,
  12 and 16 reached 1e-6 on all ten seeds. Inspect each row separately.

### Invalid Polynomial trials

All ten original trials each of GA, MOGA and simulated annealing produced
nonfinite scores (22570, 8209 and 20211 evaluations respectively). Every
one of those 50990 calls contained a DBL_MAX coordinate. The default lower
bound in `src/ga_core.c` is DBL_MIN, a positive number. After Gaussian
drift, `ga_mutate_double_singlepoint_drift` wraps a negative coordinate
once using the default upper bound DBL_MAX. Powers in the cost can then
overflow. The pilot preserves the callback behavior to measure incidence.
`first_bad` identifies the first affected call and `extreme` counts
affected calls containing DBL_MAX. Keep these trials for diagnostics and
resource accounting only. Their rates, error summaries and ERT are absent.

After observing the failure, three additional `_range` controls explicitly
set allele bounds to [0,2]. They had zero nonfinite scores. Single wrapping
still allows large overshoots. These controls do not establish hard bounds.
Review example bounds and failure handling separately before using these
examples as valid optimization references. The 0.1853 protocol stops on
invalid scores.

## Cost and repeatability

Ubuntu 26.04.1 on WSL2, Xeon X5675, GCC 15.2 Release, one thread.
CLOCK_MONOTONIC covers population creation through search including
instrumentation and example output redirected to the null device.
Process startup, compilation, final diversity and teardown are excluded.
The 430 primary trials took 6454718 calls and 14.43 measured seconds.
Including diagnostics, 460 trials took 7915728 calls and 16.23 seconds.
At 100 seeds the same primary workload projects to about 64.5 million
calls and 144 seconds plus overhead. The 35 task-size pairs in 0.1853
at 100 seeds and 100000 calls allow up to 350 million calls for a single
solver covering all pairs. Time the new adapters separately, especially
front metrics. This pilot does not measure CI wall time.

A second clean build matched all deterministic fields in 460 rows.
The 36454-record trace was byte-identical. Elapsed times vary.
The validator independently recomputes every saved champion's score.
GCC Release ran 59 tests with five expected optional skips
(`struggle5_forked`, `struggle5_mp`, `struggle5_mpi`, `struggle_mp`,
`struggle_mpi`). The S-Lang 2.3.3 configuration passed all 16 checks,
including both strict Simplex tests, both MOGA references and current
and legacy S-Lang. Both 2001-point S-Lang captures passed separately.

[OneMax controls](benchmark/0.1852/controls.csv) use 100 individuals,
64 bits and seed 12345678. All generations 0 through 100 including
champion genomes match v0.1851-0 (b811941). Scores start at 43 and
41 respectively and first reach 64 at generation 15. Windows MSVC
x86/x64 and MinGW-w64 x64 Release repeated both controls and the ten
stock Royal Road and Polynomial programs twice. All 12 LF-normalized
stdout hashes match Linux on each platform. These are existing builds
from the preceding PSO checks with unchanged library and example sources
since 8d2d103. Printed precision limits this comparison. The full
instrumented pilot ran only on Linux.

[Survival corrections](survival.md) can change other trajectories.
Replacement removes the intended victim, rescoring revisits parents
only and failed scores are discarded. ONE_PARENT admits one parent
without guaranteeing it survives. BEST_SET protects objective winners.
Pareto selection retains incomparable candidates and ties. Execution
paths share the same rules without refilling short populations. Keep
the corrected MOGA best-set output separate from `--legacy-best` and
Fisher-Yates S-Lang separate from `--legacy-sus`.

## Replay

The [compact checksums](benchmark/0.1852/SHA256SUMS) cover the Git
snapshot. The separate ZIP linked from both release plans includes
`trace.csv`, raw controls, the replay tools and its own SHA256SUMS.
Check `archive.sha256` beside the ZIP, then verify the extracted files.
Use an absolute path for REF. Start in the repository with GCC, Ninja,
CMake, Python 3 and the dependencies in INSTALL. Use a Linux filesystem.

```sh
REF=/absolute/path/to/extracted-pilot
(cd "$REF" && sha256sum -c SHA256SUMS)
tmp=$(mktemp -d)
git archive 2783a1c8da115827f1c3c45b9e2c6bd66187a0d6 | tar -xf - -C "$tmp"
cp -R "$REF/tests/benchmark" "$tmp/tests/"
cd "$tmp"
export CC=gcc CXX=g++
python3 ci/verify.py Release --out build/gcc
python3 -B tests/benchmark/pilot.py build/gcc/prefix build/series
python3 -B tests/benchmark/summary.py build/series --reference "$REF"
cmp build/series/trace.csv "$REF/trace.csv"
```

For a short replay add `--sample` to the pilot command in a fresh output
directory. Omit `cmp` in that case. The validator compares the first
seed of every configuration to the full reference. Use the archive's
`tests/benchmark` tools for replay. The original driver predates the
source hash guard. Both generated identical client sources.

For historical controls set OLD_SRC to the unpacked 0.1851-0 source
directory and OLD to its installed CMake Release prefix, both absolute.

```sh
python3 -B tests/baseline/capture.py --source "$OLD_SRC" --prefix "$OLD" --out build/ref
python3 -B tests/baseline/capture.py --source "$OLD_SRC" --prefix "$PWD/build/gcc/prefix" --out build/current
python3 -B tests/baseline/check.py cmake build/current --reference build/ref
cmp build/ref/trace.txt build/current/trace.txt
cmp build/ref/onemax_mt19937.txt build/current/onemax_mt19937.txt
python3 ci/verify.py Release --backend slang --out build/slang
python3 -B tests/baseline/slang.py . build/langtrace
python3 -B tests/baseline/check.py slang build/langtrace
```
