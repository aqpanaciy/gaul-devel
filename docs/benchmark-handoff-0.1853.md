# Benchmark Suite 0.1853 handoff (6.1)

Use [specification v1](benchmark-suite.md) and the [pilot matrix](benchmark/0.1853/matrix.json).
The matrix freezes task versions, sizes, bounds, targets, pairings and the
ordered seed lists. Its [SHA-256](benchmark/0.1853/SHA256SUMS) covers the
seed lists together with their budgets and sizes. The matrix describes
planned coverage. The runner must still version each operator configuration.

## Evidence accepted

| Input | Scope | SHA-256 of ZIP |
| --- | --- | --- |
| [benchmark-0.1852-2783a1c.zip](benchmark-baseline-0.1852.md) | schema 1, legacy-pilot-v1, historical diagnostics | fe730318907ec0d87036aeb256b338d1761d5046802c90823110cfe98e852b50 |
| [benchmark-0.1852-0-c449550.zip](benchmark-release-0.1852.md) | schema 1, release-1852-v1, example baseline | f52f38e1324f519ab605e4364516dc333c562ac95bf3a4b061e2dc676c085e43 |
| GAUL-evolution-profile.zip | e6358f3, gcc-times.csv, plain mode -1 | bc521d11cd7e22e7b9e333bcf0ddd7963132cfa21a016f560162a4e0056cadc1 |
| GAUL-merge-study.zip | e6358f3, gcc.csv, gaul control only | 3512320a12346f6f062efa7c02a0f9349e22799b36129c15d21df4aabe8cfdea |

The [release plan](https://app.notion.com/p/4393ac7cacc281579f7aeb86391fa791)
identifies the archives in sections 2.1 and 6.1. All four hashes matched.
Both example ZIP inventories passed (25 and 33 checks respectively), as
did both seven-file Git inventories. The archived specification copies
differ in introduction and link destinations only. Both core archives
passed ZIP integrity checks. Their CSV layouts were unversioned. Treat the
two selected extracts below as gaul-handoff-v1, separate from suite results.

### Example replay

Built tag v0.1852-0 (e6358f3785e783ed63780058aa0c25670c072085) in a clean
WSL2 directory. GCC 15.2.0 Release, Python 3.14.4, Ubuntu 26.04, Xeon X5675.
The library and examples were unchanged since c449550. The historical
driver writes c449550 as the profile source even on this replay. Record
the actual build separately. Build and verification took 31.907 s, with
five expected optional fork, MP and MPI skips. The full driver took
22.511 s including preparation and warm-ups. Measured trials summed to
14.201 s versus 14.694 s archived. These costs apply to the examples only.

All 43 configurations reproduced on all ten seeds (185200 through 185209,
warm-up 185199). All deterministic fields matched. The 34015 trace rows
matched byte for byte, SHA-256
`39d3336427f29c368427290dad0deff2da40350b78de74a1f1bada2acd1cd206`.
The 6454718 calls yielded 134 target stops, 276 native limits, 20 budget
stops and zero nonfinite scores. Against 2783a1c, 400 trials were unchanged.
Keep the 30 pre-fix Polynomial GA, MOGA and SA trials and the extra 30
diagnostic range trials outside the baseline. The legacy archive has
46 rows per seed including three range variants beyond its 43 main entries.

### Core replay

| GCC control | Archived median | Tag replay median | Check |
| --- | ---: | ---: | --- |
| [64-bit OneMax](benchmark/0.1853/evolution.csv), PARENTS_DIE, 1000 x 3 | 34.8913 ms | 34.1234 ms | All three final fitness values (51, 53, 53) and 64-bit champions matched exactly |
| [ties65](benchmark/0.1853/sort.csv), 1000 entities | 67740 ns | 67210 ns | All five input seeds and 30 timed round keys matched |

Evolution stores total, setup and evolution in ms. Total includes teardown.
The sort probe resets pointers inside the timer, uses ten sorts per round,
one warm-up round and six measured rounds per seed. It compares all
pointers against a stable descending reference and checks the ID table
before accepting each round. The historical timing CSV lacks output IDs.
The replay uses the public entry point and runs one implementation alone.
These observations cannot establish a speedup or full trajectory equality.
Exclude instrumented modes, modified sorting kernels and prototype-only
50000 and 100000 population runs from release timings.

## Comparisons for the new pilot

| Tasks (all v1) | Direction and target | Eligible comparisons |
| --- | --- | --- |
| onemax, leadingones, royalroad8, trap5 | Maximize, first score equal to length | Binary GA across builds or changing one operator. OneMax also permits built-in vs explicit MT19937 with isolated callbacks. |
| sphere, rosenbrock, rastrigin, ackley | Minimize, first absolute error from zero at most 1e-2, 1e-4 and 1e-6 separately | Real GA vs DE at equal calls on each instance |
| zdt1, zdt2, zdt3 | Minimize both costs, no scalar hit | MOGA BEST_SET_SURVIVE vs PARETO_SET_SURVIVE with the same ranking. Report HV, GD, IGD, Spread and ZDT3 segment coverage. |

Use 100 individuals initially. Smoke uses minimum sizes and seed 185300
at 1000 calls. Regression uses both extremes and 185310 through 185319.
Research uses every size and 185400 through 185499. Both use 100000 calls.
Deduplicate single-size instances. Reserve Research for holdout and keep
core seeds separate. Match initialization, repairs, budgets and stopping
rules. Require identical initial populations for paired estimates.
Count initialization and rejected evaluations, stop before B+1 and keep
evaluated prefixes. Continue after a hit for fixed-cost comparisons.

The examples retain native limits. Historical Royal Road has gaps and
hierarchy. Polynomial and its scalar MOGA diagnostics cannot supply real
task results or ZDT fronts. Generate fresh suite traces, population and
stream digests, frozen ZDT reference files and hashes, evaluated archives
and separate survivor fronts. No complete v1 quality series exists yet.
Add sequential PSO after matching initialization and boundary policies.
Defer SA, SD and Simplex until local evaluation costs, gradient probes and
starting points are comparable. ACO needs a graph task. Reject further
MT19937 combinations until every random decision has been audited.

## Reproduction on Linux

Check ZIP hashes before extracting to separate directories. Set REF and
PILOT to the release and historical extracts, CORE to the evolution extract,
and REPO to this checkout with the tag available. Use absolute paths.

```sh
set -eu
(cd "$REF" && sha256sum -c SHA256SUMS)
(cd "$PILOT" && sha256sum -c SHA256SUMS)
(cd "$REPO/docs/benchmark/0.1853" && sha256sum -c SHA256SUMS)
work=$(mktemp -d)
git -C "$REPO" archive e6358f3785e783ed63780058aa0c25670c072085 | tar -xf - -C "$work"
cd "$work"
CC=gcc CXX=g++ python3 ci/verify.py Release --out build/gcc
pre="$work/build/gcc/prefix"
python3 -B tests/benchmark/pilot.py "$pre" build/series --release-1852
python3 -B tests/benchmark/summary.py build/series --reference "$REF"
cmp build/series/trace.csv "$REF/trace.csv"
python3 -B tests/benchmark/compare_release.py "$PILOT" build/series
g++ -DPLAIN -O3 -DNDEBUG -std=c++11 -I"$pre/include" "$CORE/trial.cpp" \
    -L"$pre/lib" -Wl,-rpath,"$pre/lib" -lgaul -o trial
r=0
for seed in 12345678 12450407 12555136
do
    ./trial 1000 3 -1 "$seed" die "$r"
    r=$((r+1))
done > evo.csv
cut -d, -f1-8 evo.csv > actual
tail -n +2 "$REPO/docs/benchmark/0.1853/evolution.csv" | cut -d, -f1-8 | cmp actual -
g++ -O3 -DNDEBUG -std=c++11 -I"$pre/include" "$REPO/tests/benchmark/handoff_sort.cpp" \
    -L"$pre/lib" -Wl,-rpath,"$pre/lib" -lgaul -o sortprobe
./sortprobe > sort.csv
cut -d, -f1-2 sort.csv > keys
tail -n +2 "$REPO/docs/benchmark/0.1853/sort.csv" | cut -d, -f1-2 | cmp keys -
```
