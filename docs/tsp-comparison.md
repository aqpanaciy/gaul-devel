# ACO and permutation GAs on 36 travelling salesman instances

At 2,048 evaluation attempts per run, ACO produced a lower mean tour
cost than the randomly initialized GA on 33 graphs, tied on two and
lost on one. Against the GA with a nearest-neighbour start, the counts
were 30, five and one. The GA took substantially less time per attempt
on larger graphs. The [equal-time study](tsp-time.md) measures the
same searches under three wall-clock budgets.

## Design

The [original study](aco.md) used one graph and 128 attempts. This
experiment uses 36 new symmetric matrices from
[instances.py](../tests/aco/instances.py). For each size and each of
three instance indices, generate the following graphs.

- Random complete graphs have independent integer weights from 1 to 50.
- Sparse variants use the corresponding random matrix. Preserve a shuffled
  cycle to guarantee feasibility and delete each other edge with probability
  0.4. These graphs have missing edges but still have quadratic expected
  edge counts. The preserved cycle is hidden from the algorithms.
- Metric graphs use distinct points on a 50 by 50 integer grid. Round
  Euclidean distances up to the next integer.

The [reference cycles](../tests/aco/optima.csv) were calculated separately
with SciPy 1.18.1 and HiGHS. Each available undirected edge has a binary
variable. Require degree two at each vertex and minimize total cost.
Whenever the optimum consists of disconnected cycles, add a constraint
limiting the internal edges of each such vertex set S to |S| − 1 and
solve again. No Hamiltonian cycle is excluded. A connected optimum with
zero solver gap therefore attains the lower bound. An independent subset
dynamic program also matched the optima of all 18 graphs up to size 16.
The search executable receives only the matrix, size and seed count.

### Methods

Each method starts a fresh GAUL MT19937 stream for seeds 0 through 29.
The same seed identifies a paired trial. The methods consume different
numbers of draws. No algorithm receives the reference solution.

| CSV name | Construction and search |
| --- | --- |
| aco | Original weighted roulette and pheromone rules, 256 batches of eight ants |
| greedy | Random start and nearest neighbour with 20% uniform exploration, 2,048 restarts |
| ga | Uniform Fisher–Yates permutation for each initial chromosome |
| ga_greedy | The same randomized nearest-neighbour rule for the 32 initial chromosomes only. At a dead end, append the lowest unused vertex and continue |

Both GA variants use [permutation.c](../tests/aco/permutation.c) with
GAUL's integer chromosome, one vertex per gene, and the public
`ga_evolution` loop. The initial 32 evaluations count against the budget.
Each of 63 generations uses binary tournament selection, 12 pairs
producing 24 order-crossover (OX) children and eight independent inversion
children. OX copies an inclusive segment and fills the remaining positions
cyclically in the other parent's order. Inversion reverses an inclusive
segment. Each operation draws two distinct positions. Parents and children
compete for 32 places under PARENTS_SURVIVE. There is no local search,
duplicate suppression or tuning per instance.

Each attempt costs one budget unit, including a dead end or missing return
edge. The evaluator checks the permutation and closing edge. For GA
selection, a missing edge costs 1,000,000 × n + 1 in addition to the sum
of present edges. Thus fewer missing edges always rank ahead of more.
GAUL maximizes the negative cost. Only feasible cycles can improve the
reported incumbent. The constructive methods skip unavailable edges
and discard incomplete tours. This difference is important on sparse
instances. Equal attempts do not imply equal computational work.

## Results

[Raw CSV](tsp-comparison.csv) contains 4,320 trials. The table shows the
mean of 100 × (best cost / optimum − 1) at 2,048 attempts. Each size
includes nine graphs with 30 seeds each. Smaller is better.

| Vertices | ACO | GA | GA with greedy start | Greedy | Exact hits in the same order, out of 270 |
| ---: | ---: | ---: | ---: | ---: | --- |
| 10 | 0.31% | 1.21% | 0.68% | 0.34% | 232 / 210 / 221 / 241 |
| 16 | 0.80% | 11.49% | 4.90% | 4.10% | 198 / 48 / 100 / 95 |
| 32 | 4.33% | 96.63% | 31.09% | 27.78% | 38 / 0 / 0 / 0 |
| 64 | 14.31% | 338.83% | 78.01% | 69.09% | 0 / 0 / 0 / 0 |
| All | 4.94% | 112.04% | 28.67% | 25.33% | 468 / 258 / 321 / 336 out of 1,080 |

Every method eventually found a feasible tour in every trial. The random
GA had feasible incumbents in only 825 trials at 128 attempts and 967 at
512. On the 64-vertex sparse instances it had none at either checkpoint.
The other three methods had feasible incumbents in all 1,080 trials by
attempt 128. On the metric 64-vertex graphs greedy led ACO at 128 attempts
(40.99% versus 58.77% error), but ACO led at 512 (12.19% versus 32.68%).

| 64 vertices, 90 trials per family | ACO | GA | GA with greedy start | Greedy |
| --- | ---: | ---: | ---: | ---: |
| Metric | 6.49% | 140.03% | 29.59% | 26.41% |
| Random complete | 19.53% | 335.73% | 95.55% | 94.40% |
| Missing edges | 16.91% | 540.74% | 108.88% | 86.47% |

The [runner](../tests/aco/compare.py) repeats every trial three times,
requires identical non-timing data and reports the median elapsed time.
The timer includes initialization and cleanup, excluding I/O and offline
verification. Method order rotates by seed. GCC 15.2 Release on Ubuntu
26.04 under WSL2, Xeon X5675, yielded these medians in milliseconds.

| Vertices | ACO | GA | GA with greedy start | Greedy |
| ---: | ---: | ---: | ---: | ---: |
| 10 | 2.064 | 1.155 | 1.170 | 1.818 |
| 16 | 4.136 | 1.311 | 1.302 | 3.479 |
| 32 | 15.445 | 2.078 | 2.040 | 13.878 |
| 64 | 43.844 | 2.475 | 2.740 | 30.700 |

Timings on a shared host are indicative. The full run overlapped other
builds. ACO scans candidate neighbours at each step, while the GA's
permutation operators and cost calculation are linear in tour length.
Only three graph draws per family and size were used, with related
complete and sparse graphs. Repeated seeds do not add independent graphs.
The conclusions apply to these operators, settings and budgets.

## Reproduce

Use the [standalone build commands](aco.md#reproduce). The CTest
`aco_permutations` runs seed zero twice on the first instance of each
family and size. From the repository root, use a new report path.

```sh
python3 -B tests/aco/compare.py build/aco/aco_study --report build/aco/full.csv
python3 -B tests/aco/summarize.py build/aco/full.csv
python3 -B tests/aco/summarize.py docs/tsp-comparison.csv
```

Only regenerating exact references requires SciPy with MILP support.
Use `python3 tests/aco/instances.py build/aco/new-optima.csv` in that
environment. Compare objective values since multiple cycles can tie.
Regular runs use only the Python standard library and GAUL.

CSV columns identify graph family, dimension, instance, optimum, seed
and method. The costs at 128, 512 and 2,048 attempts use −1 for no
feasible incumbent. The summary excludes these from gap means and reports
the denominators. The valid count covers all attempts. The first-best
index is one-based, or zero without a feasible tour. The final route
lists vertices with the return edge implicit.

## Recommendation

Keep ACO as a candidate for the benchmark suite. Before introducing a
public API, compare a GA with edge-preserving
crossover, and the same budgeted 2-opt improvement for both methods.
Use held-out graphs and larger external instances. Keep experimental
operators and the optional exact solver outside the installed library.
