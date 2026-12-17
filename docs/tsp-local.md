# ACO and permutation GAs with a common 2-opt budget

## Equal work

With 2,048 construction attempts and exactly 16,384 exchange probes,
ACO with 2-opt had the lower mean gap. ERX benefited more from local
search. Its gap fell by 6.688 percentage points against 0.313 for ACO.
On mean cost per graph, ACO with 2-opt beat ERX with 2-opt on 24 graphs,
tied on 11 and lost on one.

| Search | Gap without 2-opt | Gap with 2-opt | Exact without | Exact with | Full quotas |
| --- | ---: | ---: | ---: | ---: | ---: |
| ACO | 4.941% | 4.628% | 468 | 545 | 1,080 |
| GA with ERX | 17.539% | 10.851% | 318 | 497 | 1,080 |
| GA with OX | 28.668% | 19.308% | 321 | 476 | 1,076 |

Each method has 1,080 graph and seed pairs. Gap is the mean of
100 × (tour cost / optimum − 1). Both primary methods spent the same
quota on every pair. The OX control had fewer than 512 feasible tours
on four sparse 64-city runs and spent 13,824 to 16,320 probes there.
No failed attempt was replaced with a free retry.

| Vertices | ACO + 2-opt | ERX + 2-opt | OX + 2-opt |
| ---: | ---: | ---: | ---: |
| 10 | 0.000% | 0.000% | 0.000% |
| 16 | 0.298% | 0.727% | 1.049% |
| 32 | 3.958% | 7.917% | 17.958% |
| 64 | 14.255% | 34.759% | 58.226% |

All three hybrids solved every ten-city case. None reached an exact
optimum at 64 cities under this budget. Against their own controls,
ERX and OX each improved mean cost on 31 graphs and tied on five.
ACO improved on 15, tied on 13 and regressed on eight. Improving an
individual tour can change later pheromone updates or parent selection.

## Equal elapsed time

| Search | 1 ms gap | 5 ms gap | 20 ms gap | Exact at 20 ms |
| --- | ---: | ---: | ---: | ---: |
| ACO | 41.151% | 11.226% | 5.742% | 507 |
| ACO + 2-opt | 40.001% | 11.337% | 5.544% | 554 |
| ERX | 34.042% | 17.150% | 12.475% | 324 |
| ERX + 2-opt | 33.144% | 11.691% | 9.138% | 499 |
| OX | 40.029% | 22.995% | 14.908% | 334 |
| OX + 2-opt | 36.710% | 18.346% | 12.701% | 486 |

All selected snapshots contained feasible cycles. ERX with 2-opt had
the lowest gap at 1 ms. At 5 ms plain ACO had a slightly lower gap
than either primary hybrid. At 20 ms ACO with 2-opt won on 23 graphs
against ERX with 2-opt, tied on 11 and lost on two. The three individual
20 ms passes gave mean gaps of 5.524–5.592% for ACO with 2-opt and
9.163–9.197% for ERX with 2-opt.

The deadlines impose an equal **cap** on probes. Actual work varies.
Only completed attempts count, including all their local work. At 1 ms
the median numbers of credited probes were 3,760 for ACO and 6,848 for
ERX. At 5 ms, 642 ACO runs and 1,045 ERX runs reached the cap. At 20 ms
the counts were 990 and 1,080. Use the fixed experiment above to compare
equal numbers of probes.

We used GCC 15.2 Release on Ubuntu 26.04 under WSL2 on a shared Xeon
X5675. Independent graphs ran on CPUs 2, 6 and 10 with rotating assignment.
The six methods ran sequentially per graph with rotating order and a
warm-up seed. Each [deadline](tsp-time.md) selects the middle attempt
count from three passes. These observations concern the tested synthetic
graphs and host. Replicate on independent instances before choosing
an operator for a public API. The [TSPLIB95 comparison](tsp-tsplib.md)
repeats these experiments on ten independent benchmark inputs.

## Protocol

The [crossover experiment](tsp-crossovers.md) provides the same 36
symmetric graphs, reference optima, 30 seeds, heuristic initialization,
inversion mutation and ACO parameters. All 3,240 fixed-budget controls
matched the earlier records apart from elapsed time. The standalone
study leaves the installed library unchanged.

Each hybrid processes its first 512 feasible tours, including the GA
initial population. Each gets 32 proposals sampled with replacement.
The separate MT19937 stream seeded with `seed ^ 0x80000000` selects
one edge uniformly and a cyclic offset from 2 through n − 2 uniformly.
This samples each unordered pair of non-adjacent edges equally, including
pairs involving the closing edge. The sequence of index pairs is shared
by feasible-tour ordinal across methods with the same seed and size.

Every proposal costs one probe, even if a replacement edge is missing
or the cost does not fall. Accept strict decreases immediately by
reversing the intervening segment. The improved permutation and its
cost enter GA selection or the ACO pheromone update. Infeasible tours
consume a construction attempt and no probes. The fixed quota favours
early search and covers a smaller fraction of the neighbourhood at
larger sizes. This experiment does not exhaustively optimize each tour.

## Reproduction

Build the [standalone target](tsp-crossovers.md#reproduction) and run
from the repository root. Omit `--cpus` for sequential execution.

```sh
python3 -B tests/aco/crossovers.py build/cross/aco_study --local --out build/local --cpus 2 6 10
python3 -B tests/aco/local_report.py build/local/fixed.csv.gz build/local/timed.csv.gz --summary build/local-summary.csv
python3 -B tests/aco/local_report.py docs/tsp-local-fixed.csv.gz docs/tsp-local-timed.csv.gz
```

The [fixed records](tsp-local-fixed.csv.gz) store three-replay median
times for 6,480 runs. The [timed records](tsp-local-timed.csv.gz)
include all 58,320 snapshots. The [summary](tsp-local-summary.csv)
uses ms = 0 for fixed work, n = 0 for all sizes and family = all for
pooled families. `ga_greedy` denotes OX. The suffix `_2opt` enables
local search. Probes count proposals, moves count accepted reversals
and full_quota counts runs reaching 16,384 probes.

The contract test checks every legal pair on a deterministic tour for
each size from 4 to 64 against full recomputation. It also checks missing
edges and quota exhaustion. The report verifies control replay, tours,
costs, deadlines, counters and consistency across search prefixes.
