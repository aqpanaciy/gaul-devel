# Permutation crossovers for symmetric TSP

## Equal evaluation budgets

ERX gave the smallest mean gap among the four GAs at 2,048 attempts
under both initializations. OX reached the exact optimum slightly more
often. ACO still beat the best GA on 30 graphs and tied on six by mean
cost over the 30 seeds.

| Method | Random start gap | Exact | Heuristic start gap | Exact | Median time at n = 64, heuristic |
| --- | ---: | ---: | ---: | ---: | ---: |
| OX | 112.040% | 258 | 28.668% | 321 | 2.74 ms |
| PMX | 115.829% | 211 | 31.181% | 280 | 2.31 ms |
| CX | 122.719% | 174 | 36.044% | 280 | 2.21 ms |
| ERX | 91.505% | 240 | 17.539% | 318 | 4.52 ms |

Each column covers 1,080 runs per method. Exact counts include all runs.
Mean gaps average 100 × (tour cost / optimum − 1) over feasible runs only.
All failures occurred on the three 64-vertex graphs with missing edges.
With random initialization, CX found a cycle in only 11 of those 90 runs
and PMX in 84. Omitting these failures favours both methods in the gap
comparison. All heuristic starts produced feasible final results.

With heuristic initialization, ERX beat OX on 609 paired runs, tied on
326 and lost on 145. Comparing mean costs per graph instead gives
25 wins, four ties and seven losses. The effect depends on size.

| Vertices | OX gap | ERX gap | ACO gap |
| ---: | ---: | ---: | ---: |
| 10 | 0.680% | 1.046% | 0.312% |
| 16 | 4.897% | 3.457% | 0.804% |
| 32 | 31.087% | 16.403% | 4.335% |
| 64 | 78.007% | 49.251% | 14.312% |

At the same budget, randomized nearest neighbour alone averaged 25.327%
and reached 336 optima. ACO averaged 4.941% and reached 468.

## Equal wall-clock budgets

Mean feasible gap by deadline, with exact hits at 20 ms out of 1,080.

| Method | Start | 1 ms | 5 ms | 20 ms | Exact |
| --- | --- | ---: | ---: | ---: | ---: |
| OX | random | 126.354% | 71.754% | 28.080% | 297 |
| PMX | random | 123.369% | 66.350% | 27.465% | 239 |
| CX | random | 146.621% | 107.501% | 45.162% | 220 |
| ERX | random | 144.834% | 89.544% | 36.064% | 253 |
| OX | heuristic | 40.164% | 23.150% | 15.198% | 334 |
| PMX | heuristic | 41.693% | 23.923% | 15.500% | 289 |
| CX | heuristic | 43.290% | 28.404% | 17.986% | 291 |
| ERX | heuristic | 34.356% | 17.176% | 12.626% | 325 |
| ACO | default | 40.468% | 11.760% | 5.822% | 507 |
| Nearest neighbour | randomized | 41.202% | 30.891% | 25.230% | 409 |

For random starts at 1 ms the feasible counts were 988 for OX, 989 for
PMX, 984 for CX and 986 for ERX. At 5 ms CX still missed four cycles.
Every other cell has full coverage.

With heuristic starts ERX had the lowest mean GA gap at all three
deadlines despite lower throughput. At 20 ms ERX completed a median
18,368 attempts against 25,440 for OX and won on 23 graphs, tied on
five and lost on eight. The individual passes gave mean gaps of
12.674–12.816% for ERX and 15.112–15.439% for OX. With random starts,
PMX had the lowest 20 ms mean gap but hit fewer optima than OX.

At 1 ms heuristic ERX had a lower pooled gap than ACO but won only
15 graphs, tied four and lost 17. At 20 ms ACO won 30 graphs, tied
five and lost one. Keep heuristic ERX as the GA candidate for a
[follow-up with equal 2-opt budgets](tsp-local.md) and keep OX as the baseline.
These descriptive results cover three synthetic instances per size
and family. The 30 seeds per graph are repeated runs on the same input.

The [timing protocol](tsp-time.md) uses one warmed-up 20 ms search
per method, graph, seed and pass, retaining snapshots at all three
deadlines. Each snapshot uses the middle evaluation count across
three passes. We ran GCC 15.2 Release on Ubuntu 26.04 under WSL2
on an Intel Xeon X5675. Three workers on logical CPUs 2, 6 and 10
ran different graphs concurrently. All ten methods for a graph ran
sequentially on the same core, rotating order by seed and pass.
Instance IDs rotated across cores between passes. This shared host
and concurrency differ from the earlier single-worker experiment.
Compare methods within this series.

## Operators and controls

The [evaluation study](tsp-comparison.md) defines the matrices, optima,
penalties and GA parameters. We reused its 36 graphs and MT19937 seeds
0 through 29. Each graph has a separate exact reference cycle.
All four GAs use the same initial population for each graph, seed and
start rule. Random starts shuffle each chromosome uniformly. Heuristic
starts use randomized nearest neighbour with 20% exploration and fall
back to the lowest unused vertex at a dead end.

The population has 32 individuals. Each generation uses binary tournaments,
12 pairs producing 24 children, eight separate inversion mutants and
parent survival. There is no local search. An invalid cycle still consumes
one attempt. A valid permutation may contain missing graph edges.

- OX copies an inclusive segment and fills the remaining positions in
  cyclic order from the other parent, starting just after the segment.
- PMX uses the same cut rule and resolves duplicate cities outside the
  copied segment by following the mapping between the two segments.
- CX alternates position cycles between parents. Each cycle starts at
  the first unassigned position.
- ERX combines both undirected edge sets, including the closing edges.
  Each child starts at the first city of its respective parent. After
  removing the current city, choose an unused neighbour with the fewest
  remaining neighbours. Break ties uniformly. If stuck, choose uniformly
  among all unused cities. Shared edges get no extra weight.

The operators consume different numbers of random draws. Matching seeds
pairs the initial populations but does not force identical later selections.
The controls are the original ACO and randomized nearest-neighbour searches.
All 4,320 fixed-budget records for both controls and the two OX starts
match the earlier data in every field except elapsed time.

## Reproduction

Build the standalone target as in [the ACO study](aco.md). The installed
library and its API are unchanged. Run from the repository root with a
fresh output directory. Omit `--cpus` for a sequential run on any platform.

```sh
cmake -S tests/aco -B build/cross -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build/cross --target aco_study
ctest --test-dir build/cross -R '^aco_' --output-on-failure
python3 -B tests/aco/crossovers.py build/cross/aco_study --out build/results --cpus 2 6 10
python3 -B tests/aco/cross_report.py build/results/fixed.csv.gz build/results/timed.csv.gz --summary build/summary.csv
python3 -B tests/aco/cross_report.py docs/tsp-cross-fixed.csv.gz docs/tsp-cross-timed.csv.gz
```

The [fixed data](tsp-cross-fixed.csv.gz) store the median elapsed time of
three deterministic replays and checkpoints at 128, 512 and 2,048 attempts.
The [timed data](tsp-cross-timed.csv.gz) contain all 97,200 snapshots.
The [summary](tsp-cross-summary.csv) uses ms = 0 for 2,048 attempts,
family = all for pooled families and n = 0 for pooled sizes. The original
labels `ga` and `ga_greedy` denote OX. The suffix `_greedy` identifies
heuristic initialization. Paired comparisons report only feasible pairs
and graphs with all 30 pairs available.

The contract test checks permutations of sizes 3 through 64, segment
retention, cycle inheritance and ERX residual degrees. The crossover
smoke test covers both budgets on two graphs with missing edges. The
offline report checks coverage, tours, costs, deadlines and consistency
between fixed and timed prefixes at the same evaluation count.
