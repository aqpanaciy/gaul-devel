# ACO and permutation GAs on TSPLIB95

## Fixed work

With 2,048 construction attempts and 16,384 2-opt probes each, ACO
beat ERX on nine of ten instances by mean cost. ERX won on eil51.
Across 300 paired runs, ACO won 261 and ERX won 39. No method found
an exact optimum at this budget.

The table reports mean percentage gap to the published optimum over
30 seeds per instance. Both GAs use heuristic initialization.

| Instance | Optimum | ACO + 2-opt | ERX + 2-opt | OX + 2-opt |
| --- | ---: | ---: | ---: | ---: |
| att48 | 10628 | 7.024 | 7.302 | 12.405 |
| eil51 | 426 | 8.654 | 7.958 | 15.243 |
| berlin52 | 7542 | 3.216 | 8.186 | 15.273 |
| st70 | 675 | 10.504 | 19.719 | 30.578 |
| eil76 | 538 | 9.665 | 15.830 | 29.603 |
| pr76 | 108159 | 10.146 | 22.323 | 34.048 |
| kroA100 | 21282 | 12.376 | 39.937 | 53.820 |
| kroC100 | 20749 | 9.210 | 44.835 | 60.227 |
| kroD100 | 21294 | 12.058 | 40.193 | 53.890 |
| rd100 | 7910 | 14.845 | 40.493 | 54.268 |

Against its own control, ERX improved on all ten instances. ACO
improved on five and regressed on five. The early 2-opt schedule
from the [synthetic study](tsp-local.md) helped the GAs more than
ACO. The sample contains four 100-city instances, including three
from the same family. Repeated seeds measure variability within an
instance and do not provide additional independent graphs.

## Wall-clock budgets

Mean gap in percent. Each row has 300 results per column except the GA
rows at 1 ms, which have 180. The gap excludes missing tours.

| Method | Fixed | 1 ms | 5 ms | 20 ms |
| --- | ---: | ---: | ---: | ---: |
| ACO | 9.758 | 119.643 | 76.849 | 17.568 |
| ACO + 2-opt | 9.770 | 114.609 | 77.684 | 18.689 |
| ERX | 32.079 | 41.098 | 33.271 | 20.489 |
| ERX + 2-opt | 24.678 | 42.665 | 29.355 | 17.535 |
| OX | 42.286 | 42.865 | 36.827 | 17.712 |
| OX + 2-opt | 35.935 | 43.691 | 35.727 | 17.555 |

The GA seeds all 32 chromosomes before scoring. On the four largest
instances no GA evaluation finished by 1 ms in the selected snapshots.
ACO returned tours on all ten. Do not rank the methods by the 1 ms
averages. At 5 ms ERX with 2-opt beat ACO with 2-opt in 296 of 300
pairs. At 20 ms the counts were 164 wins, one tie and 135 losses.
OX with 2-opt reached the berlin52 optimum once in the selected 20 ms
snapshots.

At 20 ms ERX with 2-opt completed a median 9,216 attempts against 622
for ACO with 2-opt. All 300 ERX trials and 178 ACO trials consumed the
full probe quota. Only the fixed comparison equalizes work.

## Single-worker check

The primary 20 ms ranking varied across passes. In particular ACO with
2-opt ranged from 16.850% to 26.778%. We repeated all three timed
passes sequentially on CPU 2 using the same executable and inputs.

| Method | 5 ms gap | 20 ms gap |
| --- | ---: | ---: |
| ACO | 76.140% | 16.084% |
| ACO + 2-opt | 76.865% | 16.645% |
| ERX | 32.890% | 20.174% |
| ERX + 2-opt | 28.733% | 17.303% |
| OX | 36.105% | 17.227% |
| OX + 2-opt | 35.166% | 17.090% |

At 1 ms the same coverage issue persisted. At 5 ms ERX with 2-opt
again won all ten graphs against ACO with 2-opt. At 20 ms each won
five graphs and the pooled ranking reversed. The average for ACO with
2-opt ranged from 16.625% to 16.854% across individual passes. Treat
the 20 ms ranking as host-sensitive. Keep plain ACO and ERX with
2-opt as benchmarks and avoid making local search mandatory for ACO.

## Inputs and protocol

The [TSPLIB95 archive](https://comopt.ifi.uni-heidelberg.de/software/TSPLIB95/)
supplies the coordinates and optimal tours. The [manifest](../tests/aco/tsplib.csv)
pins SHA-256 digests of the decompressed inputs and the
[published optimal lengths](https://comopt.ifi.uni-heidelberg.de/software/TSPLIB95/tsp/TSP-BEST.html).
The sample requires both files. The archive returned HTTP 404 for the
kroB100 and kroE100 tour files, so those cases were excluded.

The loader handles the selected symmetric coordinate instances only.
It maps city IDs to zero-based indices, rounds EUC_2D distances to the
nearest integer with halves rounded up and uses ceil(sqrt((dx² + dy²)/10))
for ATT. It verifies the complete reference cycle including its return
edge. Only the matrix goes to the solver. The experiment raises the
standalone runner limit from 64 to 100 without changing the library.

The six methods, seeds 0 through 29, three passes, warm-up, rotation
and deadlines follow the [2-opt protocol](tsp-local.md). Each hybrid
uses 32 probes per feasible tour for its first 512 such tours. Every
fixed run replayed three times with identical non-timing fields.
GCC 15.2 Release ran under Ubuntu 26.04 on WSL2 on a shared Xeon X5675.
Workers on logical CPUs 2, 6 and 10 ran different graphs concurrently.
Each graph used a single worker, rotating between passes. Each deadline
selects the middle evaluation count across three passes.

## Replay

Build the [standalone study](tsp-crossovers.md#reproduction). Run from
the repository root with new output directories. Only the first command
needs network access. The ordinary CTest suite uses generated inputs.

```sh
python3 -B tests/aco/tsplib_cases.py build/tsplib --fetch
python3 -B tests/aco/crossovers.py build/cross/aco_study --tsplib build/tsplib --out build/series --cpus 2 6 10
python3 -B tests/aco/crossovers.py build/cross/aco_study --tsplib build/tsplib --timed-only --out build/solo --cpus 2
python3 -B tests/aco/local_report.py docs/tsp-tsplib-fixed.csv.gz docs/tsp-tsplib-timed.csv.gz --tsplib build/tsplib --summary build/summary.csv
python3 -B tests/aco/local_report.py docs/tsp-tsplib-fixed.csv.gz docs/tsp-tsplib-solo.csv.gz --tsplib build/tsplib --summary build/solo.csv
```

Omit `--cpus` on systems without Linux affinity support. To check a new
run, substitute its fixed.csv.gz and timed.csv.gz paths in the report
commands. The [fixed data](tsp-tsplib-fixed.csv.gz) contain 1,800 trials.
The [primary](tsp-tsplib-timed.csv.gz) and [single-worker](tsp-tsplib-solo.csv.gz)
files each contain 16,200 snapshots. The [summary](tsp-tsplib-summary.csv)
and [single-worker summary](tsp-tsplib-solo.csv) use the instance name as
family and the zero-based manifest row as instance. The fixed rows
(ms = 0) are shared. Method names follow the 2-opt study.
