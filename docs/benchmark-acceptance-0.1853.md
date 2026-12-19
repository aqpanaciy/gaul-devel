# GAUL Benchmark Suite 0.1853 acceptance

The control revision is `0009630e4e49c4bc4c9d8e85d54db41b151484b9`.
This identifies the GAUL source and sequential worker. The acceptance
changes add parallel scheduling of independent trials, analysis safeguards,
verification scripts and documentation. The [analysis file hashes](benchmark/0.1853/acceptance/analysis.sha256)
identify the Python sources used for this run (CRLF for series.py and portability.py from the Windows source archive, LF for the other three).
No solver, matrix or reference
threshold changed. This checkpoint covers the suite only. It does not
change the installed version or designate a release candidate.

## Clean builds and example

Use [INSTALL](../INSTALL) with Ninja in separate Release directories,
first without and then with `--benchmarks`. Each build passed the installed
C and C++ checks (50/50), including the separate save/load exercise
in the verification workflow. The table counts CTest results per build.

| Host | Library passed | Disabled by configuration | Suite when enabled |
| --- | ---: | ---: | ---: |
| GCC 15.2.0, Linux x86-64 on WSL2, Python 3.14.4 | 55 | 5 | 14/14 |
| MSVC 19.52 x64, Windows, Python 3.14.10 | 47 | 9 | 14/14 |

The default builds skip MPI, OpenMP and the disabled struggle5 fork
case. Windows also omits the POSIX fork and thread variants. No suite
test was skipped. For the other compilers, sanitizers and the independent
84-trace binary comparison see the earlier
[portability checks](benchmark-portability-0.1853.md). Only K2 was
rebuilt across all five configurations in this acceptance pass.

The [published example](../benchmarks/README.md) runs 64-bit OneMax with
GA, MT19937, seed 185310 and 100000 calls. Both platforms first hit 64 at
call 2811, finished the full budget and produced the same `trace.csv`
SHA-256 `566ae5c3a5ed28c59710c88f94eb22c40a371c70e894473522be49ff9e9c37f1`.
Elapsed time and process memory vary.

## Research controls

Run the [Research commands](../benchmarks/README.md#research-quality-run)
on the [frozen matrix](benchmark/0.1853/matrix.json). This series used
GCC Release (`-O3 -DNDEBUG`), a Xeon X5675 and ten concurrent processes.
The scheduled series took 1101 seconds before compaction and auditing.
Each worker owns one sequential trial. The order seed is 185301.
All 73 configurations use seeds 185400 through 185499 and a budget of
100000 evaluations. The 16 binary GA cells, 48 real GA, DE and Classic
PSO cells and nine ZDT policy cells cover the eleven tasks.
Use these results for quality. Concurrent elapsed times are diagnostic
and excluded from paired effects. Use the serial runner for timing.

Of 7300 trials, 7000 completed the budget. The workers performed
716825246 objective evaluations including partial runs. All 300 early
stops were native `pareto_set` on ZDT1–3, 100 per task. The live entity
count reached 10000 in 194 trials and 9999 in 106. A pair requires two
free slots. These runs contribute to the failure ledger and have no
fixed-budget quality estimate. This limitation also appeared in the
pilot. A resource stop does not indicate failure to find an optimum.

For seed 185400 a second serial pass matched all 64 single-objective
trace hashes and all nine ZDT front files byte for byte. The nine ZDT
traces also matched field by field except for `peak_bytes`, a process
memory sample that varied between runs. No search field was rounded or
excluded. Use `--serial WORKER RAW` with acceptance.py to repeat this
check against a raw tree using the original toolchain.

The independent evaluator checked 1826296 distinct consecutive real
score records. The highest error used 11.75% of the permitted tolerance
(Rastrigin, rounded up). The Research seeds are new, so there is no
cross-version trace oracle for them. The 84 existing Smoke and Regression
controls remain separate.

### Largest registered instances

Counts are successful trials out of 100 at the exact binary optimum or
absolute error at most 1e-6 for real tasks. A zero is a measured outcome.
A dash indicates a method outside the design.

| Task | Size | GA | DE | PSO |
| --- | ---: | ---: | ---: | ---: |
| OneMax | 256 | 100 | — | — |
| LeadingOnes | 256 | 0 | — | — |
| Royal Road 8 | 256 | 0 | — | — |
| Trap-5 | 255 | 0 | — | — |
| Sphere | 20 | 100 | 0 | 100 |
| Rosenbrock | 20 | 0 | 0 | 0 |
| Rastrigin | 20 | 1 | 0 | 0 |
| Ackley | 20 | 100 | 0 | 98 |

The registered fixed DE configuration missed every strict 20D target.
Do not generalise this result to tuned or adaptive DE. Rosenbrock at
20D needs a more informative comparison than hits alone. Use the error
distributions and the two less stringent targets as well.

For ZDT, compare median survivor hypervolume at the last completed
population. Higher is better within each task. The external archive has
separate metrics. No native Pareto trial reached the full budget.

| Task | Dimension | BEST_SET | NSGA-II |
| --- | ---: | ---: | ---: |
| ZDT1 | 30 | 0.584999 | 0.870619 |
| ZDT2 | 30 | 0.233704 | 0.537319 |
| ZDT3 | 30 | 0.519524 | 1.32875 |

NSGA-II retained a median of five ZDT3 segments versus one for BEST_SET.
This is evidence for bounded diversity preservation under this protocol.

### Evidence and replay

- [Research report](benchmark/0.1853/acceptance/output/report.md),
  [target hits](benchmark/0.1853/acceptance/output/summary.csv),
  [distributions](benchmark/0.1853/acceptance/output/distributions.csv)
  and [paired effects](benchmark/0.1853/acceptance/output/effects.csv).
  The bootstrap intervals are exploratory. Confirm signals on fresh seeds.
- [Compact input](benchmark/0.1853/acceptance/input.tar.gz) contains
  `input/manifest.json`, `input/runs.csv` and their checksums. It retains
  configuration, worker and library hashes, seed identity, calls, failure
  reasons and per-trial inventory hashes. The [audit](benchmark/0.1853/acceptance/portability.json)
  lists exclusions and independent score checks.
- The full [raw archive checksum](benchmark/0.1853/acceptance/trials.sha256)
  identifies the separate `trials.tar.gz` containing the complete `raw/`
  tree. Retain this archive for individual genomes, traces and fronts.
  The archive copy passed all 7300 internal checksum lists (37700 files).
  The compact data alone cannot repeat the independent score audit.

From the repository root, use Python 3.14 for the recorded byte-level
comparison. The first command checks the tracked checksum lists and
regenerates both the 730-trial pilot and the Research report in a temporary
directory. Supply `--archive /path/to/trials.tar.gz` to check the external
copy too. To repeat the raw audit, extract the verified archive into a
fresh directory and rerun compact.py and portability.py on its raw folder.

```sh
python3 -B benchmarks/acceptance.py
python3 -B benchmarks/core/sort/test_analysis.py
python3 -B benchmarks/core/regression/test_regression.py docs/benchmark/0.1853/acceptance/gcc docs/benchmark/0.1853/acceptance/msvc
```

The two 0.1852 pilot ZIPs matched their original digests and all 25 and
33 internal checksums respectively. The release trace also passed
`benchmarks/binary/check_legacy.py` with 5527 Royal Road scores. Keep
these legacy configurations separate from v1 and its Royal Road 8 task.

## Core handoff for 0.1855

Use the [original measurements](benchmark/0.1853/core) with their own
source revisions and the [pinned detector inputs](../benchmarks/core/regression/reference.json).
The acceptance pass repeated deterministic controls on fresh GCC and MSVC
x64 builds and measured K6 separately. It did not replace the original
large timing series. For K1, K3, K4 and K5 use the seeds specified in
their manifests (12345678, 12450407 and 12555136 where three are used).
Use Release builds with the exact compiler flags and features in the
manifests. Never install instrumented libraries.

| Study | Reproduced evidence and limits | Implication |
| --- | --- | --- |
| [K1 evolution](benchmark-core-k1-0.1853.md) | Per host, four counter rows and 16 population and RNG snapshots through 10000. Callgrind 3.26 again attributed 606993640 instructions (82.74%) to ga_get_entity_id at N=2000. | Prioritise ID lookup and batch retirement for cheap objectives. This instruction share is specific to three OneMax generations. |
| [K2 sorting](benchmark-core-k2-0.1853.md) | Boundary, large-tail and survival checks on GCC, Clang, MSVC x86/x64 and MinGW-w64 x64. Offline audit of 161340 measurements. | Prioritise stable partial ranking with exact tail semantics. Preserve custom callback order. Bounded scores and stable reversal need separate checks. |
| [K3 entities](benchmark-core-k3-0.1853.md) | All 210 phase states and counter rows per host. Three expected allocation failures and merge fallback per host. | Check reverse lookup, destructor order, ID reuse and logging arguments. Measure retained capacity and refill together. |
| [K4 fitness](benchmark-core-k4-0.1853.md) | All 150 final populations and call counts per host, including delayed workloads. | Keep cheap, expensive and Pareto workloads separate. Synthetic delay cannot predict application cost. |
| [K5 trajectories](benchmark-core-k5-0.1853.md) | Per host, 45 streams and 183 boundaries, including 15 binary continuations. All matched that host's archived hashes. | Preserve event order, RNG and ranked IDs. The binary continuation harness does not provide general library checkpoints. |
| [K6 detector](benchmark-core-k6-0.1853.md) | [GCC](benchmark/0.1853/acceptance/gcc/report.md) and [MSVC](benchmark/0.1853/acceptance/msvc/report.md) detected extra lookup, shifts, evaluation, tie-order change and slowdown. Clean and replay passed. | Confirm timing on an idle host. The 5% review and 10% slowdown rules are provisional and separate from CI. |

The original K1 60-second cap stopped both hosts at 50000 and 100000.
The 150-second retry recovered 50000. The 100000 phase runs were skipped
after timeout. No speed estimate is available for that point. The new
Callgrind total was 733582326 instructions, 77 above the earlier total.
The attributed lookup count matched exactly. Only GCC was profiled this way.

The K5 cross-compiler baseline remains 40/45 exact streams. One Rosenbrock
mutation and four ZDT3 streams differed in floating-point data. IDs, ranks,
event order, evaluation counts and generator bytes agreed for these runs.
Each compiler retained its own strict comparison. See K5 for first differences.

Build [K1](../benchmarks/core/README.md), [K2](../benchmarks/core/sort/README.md),
[K5](../benchmarks/core/trajectory/README.md) and [K6](../benchmarks/core/regression/README.md)
in separate directories. For K5 use two fresh Release builds as control
and candidate, then verify the event archive. The earlier K5 run compared
Release with Debug. Build identities therefore differ in the manifests,
while all three result CSVs matched byte for byte per host. Use the K6 README replay
command for K1 and K3–K5. Run the K6 proof after all other jobs exit.
Compare affected controls again after 0.1854 changes and collect fresh
paired measurements before optimising in 0.1855.

## Release scope still to review

The [ROADMAP](../ROADMAP) also lists work outside the suite.

- GA, DE and PSO share the real matrix. [Local search experiments](pso-local.md)
  and [coupled-variable studies](de-basis-0.1853.md) provide additional
  evidence. The 73-cell matrix has no standalone local solver arm.
- The public [PSO API](pso-api.md) still offers disabled or partial restart.
  The shared local-search interface and Elite and Jump restarts remain open.
- Review the Mitchell Boolean and De Jong examples, binary-tree chromosomes,
  linked-list operators and example, and the proposed move from SLList
  entity data to arrays. Existing list allocation and copying do not
  demonstrate the operator set.
- Review online and offline statistics, convergence functions, additional
  replacement operators and their documentation. The suite adds tests
  and offline analysis. It does not establish completion of these library
  changes. Decide their release scope before tagging 0.1853.
