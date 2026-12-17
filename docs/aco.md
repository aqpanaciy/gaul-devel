# Ant colony optimisation study for 0.1852

The [extended comparison](tsp-comparison.md) covers 36 additional graphs,
two permutation GAs and a larger evaluation budget. The measurements below
describe the original ten-vertex fixture only.

Keep the sequential prototype in [tests/aco](../tests/aco). Both methods
found the optimum on all 30 seeds. The randomized nearest-neighbour
baseline needed fewer evaluations to get there on this instance.
This result does not establish a general advantage for either method.
After the [TSPLIB comparison](tsp-tsplib.md), the library adopted the
[symmetric TSP API](aco-api.md). The prototype remains an independent
reference for deterministic replay.

## Reproduce

From the repository root in a POSIX shell, use a fresh directory.

```sh
cmake -S tests/aco -B build/aco -G Ninja -DCMAKE_BUILD_TYPE=Release -DGAUL_BUILD_EXAMPLES=OFF
cmake --build build/aco --target aco_study
ctest --test-dir build/aco -R '^aco_' --no-tests=error --output-on-failure
python3 tests/aco/verify.py build/aco/aco_study --report build/aco/results.csv
```

For Windows use a Visual Studio developer prompt or w64devkit, Python 3.9+
and the executable suffix `.exe`. Use `python` for the report. The output
path must be new. For a single series in a POSIX shell run
`build/aco/aco_study < tests/aco/graph.txt`. The program expects this
specific fixture and uses its known optimum only for reporting.

## Problem and budget

[graph.txt](../tests/aco/graph.txt) is a complete symmetric matrix of
integer costs for vertices 0 through 9. Minimize the sum around a closed
tour visiting each vertex once. The closing edge is implicit in the CSV.
Read the tour as text to preserve a leading zero. An optimal cycle is
`0 1 3 7 6 9 8 2 5 4 0` with cost 121. The Python verifier fixes start 0
and exhausts all 9! permutations, including reverse tours. It checks each
reported permutation, cost, gap, count and replay independently of timing.

Both searches allocate a fresh GAUL MT19937 handle for each seed 0–29
and method. They choose a uniform starting vertex for every attempt.
They inspect the same unvisited neighbours in ascending vertex order.
The common evaluator charges one call per attempt, including a dead end
or a missing closing edge. A rejected tour cannot improve the incumbent
or deposit pheromone. Both methods exhaust 128 attempts even after finding
the optimum. A separate check of the winning tour lies outside the search
and timing budget. The first minimum wins ties.

- **ACO** uses 16 batches of eight ants. Initially all trails equal 1.
  Sample each edge with probability proportional to
  `tau[u,v] / (1 + cost[u,v])^2`. Every ant in the batch sees the same
  trails. After the batch, multiply trails by 0.75 with a floor of 1e-6,
  then add `10 / (1 + tour_cost)` to both directions of every traversed
  edge of each valid tour, including the closing edge.
- **Greedy** chooses the nearest available vertex with probability 0.8
  and a uniformly random available vertex otherwise. The lowest index
  breaks distance ties. Every attempt is a fresh restart.

## Measurements

[Per-seed results](aco.csv) were collected on Ubuntu 26.04.1 under WSL2,
GCC 15.2 Release, Intel Xeon X5675. The absolute gap is cost minus 121.
All 3,840 attempts per method were valid. Mean, median and worst final
gap were zero. The table counts seeds reaching 121 by each budget.

| Method | 8 | 16 | 32 | 64 | 128 | Median first hit | Range | Median time per 128 attempts |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| ACO | 2 | 9 | 15 | 24 | 30 | 33 | 5–108 | 100.45 µs |
| Greedy | 9 | 14 | 27 | 30 | 30 | 17 | 1–53 | 104.20 µs |

`first_best` is the one-based evaluation index of the final best cost.
It is a first hit here because all seeds reached the optimum.
`elapsed_us` is the median of 11 repetitions per seed, including stream
creation and destruction, excluding file I/O. The table reports the median
across the 30 seeds. The methods alternate execution order by seed.
These short timings are descriptive and unsuitable as CI thresholds.
Repetitions reuse seeds and do not increase the statistical sample size.

All non-timing fields agreed across GCC Release, Clang Debug with
ASan/LSan/UBSan, MSVC x86/x64 and MinGW-w64 x64 Release.

## Boundaries and next decision

Zero cost is legal. The offsets in both formulas avoid division by zero.
An absent edge uses -1. The diagonal must be zero and off-diagonal costs
must be symmetric and at most 1,000,000. The C contract test covers a
zero-cost graph, a disconnected vertex, a missing return edge, duplicate
vertices, the roulette choice before and after reinforcement, symmetric
deposits, evaporation endpoints, invalid parameters and a partial batch.
The study stores dense costs and trails, a batch of paths and linear
scratch space. For n vertices and m ants this takes O(n² + mn) space
and O(mn²) work per batch. With four-byte integers and eight-byte doubles
the active part of the two matrices here occupies 1,200 bytes. The extended
runner reserves space for up to 64 vertices (49,152 bytes for both matrices).

Before proposing a reusable interface, specify ownership of graph
storage, handling of infeasible tours, directed
edges, memory limits and stream selection. Keep the existing GAUL default
generator unchanged. The TSP comparison is a possible extension to the
0.1853 benchmark suite.
