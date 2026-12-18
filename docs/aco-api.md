# Ant colony optimisation for the symmetric TSP

GAUL 0.1852 adds a sequential Ant System solver for a weighted,
undirected graph. It returns the best Hamiltonian cycle observed within
a fixed budget. It does not certify optimality or prove infeasibility.
The entry points live in [gaul.h](https://github.com/aqpanaciy/gaul-devel/blob/master/src/gaul.h) and link through
`GAUL::gaul`. With Autotools link libgaul and libgaul_util.

## Example

```c
#include <gaul.h>
#include <inttypes.h>
#include <stdio.h>

int main(void)
{
    const int weights[] = {
        0, 3, 8, 2,
        3, 0, 1, 7,
        8, 1, 0, 4,
        2, 7, 4, 0
    };
    int tour[4], i;
    ga_aco_tsp_options options;
    ga_aco_tsp_result result;
    ga_aco_status status;

    ga_aco_tsp_defaults(&options);
    options.seed = 42;
    options.attempts = 128;
    status = ga_aco_tsp(4, weights, 16, &options, tour, 4, &result);
    if (status != GA_ACO_OK) {
        fprintf(stderr, "ACO status %d\n", (int)status);
        return 1;
    }
    printf("Cost %" PRIu64 "\n", result.cost);
    for (i = 0; i < 4; ++i) printf("%d -> ", tour[i]);
    printf("%d\n", tour[0]);
    return 0;
}
```

This example has a minimum cost of 10. Either orientation and any
starting city describe the same cycle.

## Interface and ownership

```c
void ga_aco_tsp_defaults(ga_aco_tsp_options *options);
ga_aco_status ga_aco_tsp(int n, const int *weights, size_t weight_count,
                         const ga_aco_tsp_options *options,
                         int *tour, size_t tour_capacity,
                         ga_aco_tsp_result *result);
```

* Supply at least three cities. The flat row-major matrix must contain
  exactly n × n integers. Entry i × n + j is the cost from i to j.
  Use a zero diagonal, symmetric weights from zero through INT_MAX
  and −1 for a missing edge. Zero-cost edges are valid.
* The caller owns all buffers. Use distinct, non-overlapping storage.
  Counts are numbers of elements. Both output pointers are required.
  Provide space for at least n integers in tour. The solver retains
  no pointers after return. It does not need a GAUL population,
  random_init or global configuration.
* Pass NULL for default options or initialize the structure with
  ga_aco_tsp_defaults before overriding individual fields. Passing
  NULL to the initializer has no effect.
* Each invocation owns its MT19937 streams. Separate calls can run
  concurrently with distinct outputs. Sharing immutable inputs is safe.
  Neither the built-in generator nor application-owned streams advance.

| Option | Default | Meaning |
| --- | ---: | --- |
| seed | 0 | Any 32-bit unsigned seed, including zero |
| ants | 8 | Positive batch size before pheromone updates |
| attempts | 2048 | Positive total including incomplete tours and missing closing edges |
| evaporation | 0.25 | Fraction removed per batch, finite and in [0, 1] |
| two_opt_tours | 0 | Number of initial feasible tours eligible for 2-opt |
| two_opt_probes | 0 | Exchange proposals per eligible tour |

Both 2-opt fields must be zero or both positive. Enabling local search
requires at least four cities. To reproduce the [2-opt study](https://github.com/aqpanaciy/gaul-devel/blob/master/docs/tsp-local.md),
use 512 tours and 32 probes per tour. Each proposal counts even when
the new edges are unavailable or the exchange is rejected. Local search
is optional because its benefit varied across [TSPLIB cases](https://github.com/aqpanaciy/gaul-devel/blob/master/docs/tsp-tsplib.md).

| Status | Output contract |
| --- | --- |
| GA_ACO_OK | tour contains n distinct zero-based city indices. The return to tour[0] is implicit. result contains the statistics below. |
| GA_ACO_NO_TOUR | No feasible cycle was found. tour stays untouched. Only result.attempts is nonzero. |
| GA_ACO_INVALID | Invalid dimensions, buffer sizes, matrix, pointers or settings. Both outputs stay untouched. |
| GA_ACO_NO_MEMORY | Temporary allocation failed. Both outputs stay untouched. |

The result records the 64-bit total cost including the closing edge,
the number of attempts, feasible cycles and the one-based best_attempt.
Ties keep the first cycle. The 64-bit counters probes and moves record
2-opt proposals and accepted improvements respectively. Check status
before using cost because a valid cycle may cost zero.

## Search and resource limits

Trails start at one. Ants start uniformly, then choose among available
unvisited neighbours with weight proportional to pheromone divided
by (1 + distance) squared. Cities are scanned in ascending order.
A dead end uses one attempt. A partial final batch uses only the
remaining attempts. After each batch, trails evaporate with a floor
of 0.000001. Each feasible tour deposits 10 / (1 + cost) on both
directions of every traversed edge.

2-opt draws non-adjacent edges with replacement from a separate
MT19937 stream seeded with seed XOR 0x80000000. Only strict improvements
are accepted. The improved cycle supplies both the record and deposits.
Repeat runs use deterministic seeds. Floating-point differences may
change roulette selection across compiler settings or architectures.

The library allocates dense double trails and stores one batch of paths.
For b = min(ants, attempts), scratch space is O(n² + b × n). Construction
takes O(n²) per attempt. An accepted reversal takes O(n) in the worst
case. The 100-city limit belongs to the standalone study. The library
checks size arithmetic and relies on available memory. Choose budgets
and input sizes appropriate to the host.

## Validation

The installed [C client](https://github.com/aqpanaciy/gaul-devel/blob/master/tests/consumer/aco.c) covers the original
ten-city trajectory, missing edges, deterministic replay, local search,
large costs, invalid inputs and the built-in PRNG. The C++ client calls
both functions. The API adds two symbols without changing existing
population, entity or saved-state layouts.

From the repository root, replay the fixed-budget records against a
CMake shared installation using Python of the same architecture.
Replace the library path with prefix/bin/gaul.dll on Windows.

```sh
python3 -B tests/aco/replay_api.py prefix/lib/libgaul.so
python3 -B tests/aco/tsplib_cases.py build/tsplib --fetch
python3 -B tests/aco/replay_api.py prefix/lib/libgaul.so --tsplib build/tsplib
```

The first command checks 2,160 synthetic trials. The last adds 600
TSPLIB trials. Both compare complete tours, costs, first-best indices,
attempt counts, feasibility and 2-opt counters against the independent
study. Time measurements are excluded.
