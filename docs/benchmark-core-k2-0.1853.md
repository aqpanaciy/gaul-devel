# K2 · Sorting and survivor selection

The most expensive ranking case in this study occurs when parents
compete with offspring. With 1000 parents and 1900 children, the
default ranker takes the historical shuffle path. It consumes 63–79%
of the PARENTS_SURVIVE call. Optimising Merge Sort alone leaves this
case untouched. With PARENTS_DIE, ranking consumes only 1.65–3.23%
of survival and a smaller fraction of the full cycle.

[Reproduction and contracts](../benchmarks/core/sort/README.md)
· [Manifest](benchmark/0.1853/core/k2/manifest.json)
· [Per-build results](benchmark/0.1853/core/k2/summary.csv)
· [Raw CSVs in gzip JSON](benchmark/0.1853/core/k2/measurements.json.gz)
· [SHA-256](benchmark/0.1853/core/k2/SHA256SUMS)

## Compared work

The library revision was `26854d34586c3892f362d157755cd5fc982766cf`.
The original private kernels and experimental alternatives run only
in the K2 project. The installed library and public ABI are unchanged.
All five builds used the same Xeon X5675 host. GCC 15.2 and Clang 21.1
ran under WSL2. MSVC 19.52 x86 and x64 and MinGW-w64 GCC 16.2 x64 ran
on Windows. Compare times within one environment.

The first pass covered 83,820 timed batches. Concurrent jobs shared
the host. A second pass ran one benchmark at a time for 77,520 more
batches, repeating full sorts, insertion blocks, key counts, survival
and the 1000 and 10000 OneMax comparisons. The large OneMax pair ran
on GCC and MSVC x64. The partial path and 100-individual cycle have only
the initial series. On 16 elements, 14 single-call shuffle timings
were below clock resolution. The raw archive retains the pilot.
Complete partial strata below 10000 were remeasured in batches on
all five builds. The summary uses those replacements once.

Each cell uses five seeds and six measured rounds after warm-up.
Percentages below are paired time reductions from the sequential
repeat. Pair each method with the reference on the same input and
round and take medians first within seed and then across seeds.
A negative number means a slowdown. The ratio of separately computed
medians can differ. The two passes share seeds. They do not provide
ten independent observations.

## Isolated sorting and full evolution

| Build | 65 integer scores, N=1000 | 65 integer scores, N=10000 | OneMax N=1000 | OneMax N=10000 |
| --- | ---: | ---: | ---: | ---: |
| GCC | 84.74% | 86.46% | 1.20% | −0.05% |
| Clang | 85.12% | 90.76% | 2.21% | — |
| MSVC x86 | 72.12% | 76.30% | 0.96% | — |
| MSVC x64 | 82.96% | 90.03% | 1.11% | 0.13% |
| MinGW-w64 | 83.57% | 83.16% | 1.52% | — |

All columns compare stable counting with the reference. All five seeds
on all builds favoured direct counting for isolated 65-value sorts
at both sizes. For N=10000 the initial full-cycle gains were 3.56% on
GCC and −0.96% on MSVC x64. The sequential repeat produced −0.05%
and 0.13% respectively. Two of five seeds favoured counting on GCC
and three on MSVC x64. The full-cycle evidence does not establish a
portable speedup. The [K1 profile](benchmark-core-k1-0.1853.md)
explains why removing a substantial fraction of ranking time has
little effect on the entire three-generation job.

The historical 10% sort reduction was exceeded for the two integer
fixtures. The paired full-cycle medians stayed inside the historical
5% slowdown allowance on the tested pairs. These are comparison
points for future candidates. K2 does not ratify a production change.

### Other alternatives

- Reversing the pointer array and then restoring each equal group
  reduced time by 66.46–86.25% on reversed groups at N=10000.
  All five seeds favoured it on every build.
- Insertion blocks of 16 saved 8.15–19.63% on 65 integers at 10000.
  The separate block sweep favoured 32 or 64 for unique and 65-value
  inputs at 1000 and 10000. It covered widths 4, 8, 16, 32 and 64.
  These choices do not generalise to every pattern.
- Reusing temporary storage changed 65-integer time at 10000 by
  −0.28% to +3.49%. A warm buffer saves allocations but retains memory.
  Leave lifetime and memory policy to a separate design.
- The combined strategy saved 77.13–91.24% on the 65-integer case
  at 10000. It also lost 10.4% on the symmetric peak at 1000 on GCC.
  Retain the simple reference path as a control for each distribution.

### Cardinality boundaries

At N=512 the same dispatch transition occurred on all five builds
and every seed. The fractional test has exactly the indicated number
of distinct finite doubles. The integer test uses zero-based keys.

| Domain | Keys | Path | Paired time reduction across builds |
| --- | ---: | --- | ---: |
| Fractional | 96 | Stable hash buckets | 43.77% to 56.96% |
| Fractional | 97 | Probe then merge | −15.16% to −8.36% |
| Integer | 256 | Direct counting | 71.78% to 85.61% |
| Integer | 257 | Probe then merge | −8.28% to −3.35% |

The probe pays to discover ineligibility and then falls back to merging.
These cliffs are specific to the candidate limits. The sweep used
2, 8, 32, 65, 96, 97, 128, 256, 257 and 512 keys where N permits,
at N=128, 512, 1000 and 10000.

## Survivor selection

The controlled pool has 2.9N candidates before the policy is applied.
The table reports default ranking at N=1000. The final column is the
range across builds of the share of survival spent inside sorting.
Each share uses total sorting time divided by total survival time.

| Policy | Ranked | Retained | Path | Sort share |
| --- | ---: | ---: | --- | ---: |
| PARENTS_DIE | 1900 | 1000 | Merge | 1.65–3.23% |
| ONE_PARENT_SURVIVES | 1901 | 1000 | Merge | 1.78–3.21% |
| PARENTS_SURVIVE | 2900 | 1000 | Shuffle | 63.25–78.59% |
| RESCORE_PARENTS | 2900 | 1000 | Shuffle | 57.49–72.83% |
| BEST_SET_SURVIVE | 2900 | 1000 | Shuffle | 62.32–76.66% |
| PARETO_SET_SURVIVE | 2900 | 1500 | Shuffle | 25.85–32.01% |

At 2900 candidates the merge guard requires a target of at least
1449. Retiring parents before sorting reduces the pool to 1900 or
1901, so a target of 1000 allows merging. RESCORE_PARENTS evaluated
exactly the 1000 parents again. In the vector fixture 1500 candidates
are mutually nondominated. Pareto retained the full front, including
the part beyond the requested population size. Best-set retention
protected both objective winners. A partial replacement must preserve
the order of the tail because both policies may consult it.

## Correctness and next steps

The full and partial matrices include unique values, samples from
65 integer and fractional scores, binary values, constant arrays,
ordered, reversed, reversed with ties and symmetric peak inputs.
At 10000 the study verified both 4998 and 4999 as cutoffs with the
entire array checked. The comparison also covers signed zero, nonfinite
values and allocation failures. Each policy exercised all eleven
dispatch settings with the built-in ranker and a custom comparator.
The latter must preserve the complete sequence of comparison pairs.
No timing claim applies to a user callback.

The boundary, large-tail and policy checks passed on all five builds.
Clang Debug with ASan, leak detection and UBSan passed the boundary
and policy checks separately. The offline Python audit checks all
161,340 measurements, replay, invalid rows and missing or duplicated
pairs. No production source, workflow or public header was changed.

For 0.1855 prioritise a partial-ranking candidate with exact tail
semantics. Test it separately for each survivor policy and retain
shuffle for custom callbacks. For finite full sorts, investigate
direct counting with a known bounded score domain and stable
reversal. Repeat the boundary cases before adopting a probe.
K3 should isolate the cost of ID lookup, pointer movement and
allocation during parent removal. Those operations still dominate
many of the workloads where merging is already available.
