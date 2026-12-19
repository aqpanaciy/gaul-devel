# K3 · Entity lifecycle, memory and logging

This 0.1853 study uses the GAUL sources at `2882e716abe87e9b2a5846e303ea7c929fc32be4`.
The [standalone harness](../benchmarks/core/memory/README.md) leaves the
production library, API, ABI and CI unchanged. See the [GCC data](benchmark/0.1853/core/k3/gcc/report.md)
and [MSVC data](benchmark/0.1853/core/k3/msvc/report.md).

## Protocol

One Xeon X5675 host, one sequential worker at a time, GCC 15.2 on WSL2
and MSVC 19.52 x64 on Windows 10, Release. Each size (100, 1000, 2000,
5000 and 10000) uses three fresh processes per build with the K1 seeds
12345678, 12450407 and 12555136. Integer fixtures are deterministic
repetitions. Only evolution consumes the seed. Logging order alternates
by seed parity. No separate warm-up precedes the cold creation.
The warm case reuses the same population after removing every entity.
This controls capacity reuse, not processor caches or OS residency.

The OFF build uses stock GAUL. External clocks bracket each operation.
The ON build counts loop iterations and tracks GAUL heap payload.
Verification and fingerprinting follow the clock in both runs. The
integer workload includes tag bookkeeping and a checking chromosome
destructor. Each checkpoint compares size, capacity, deaths, callback
count, evaluations and fingerprint within a toolchain. Cross-platform
checks omit callback counts because the logging implementations differ.
These are phase checkpoints, not full generation histories. K1 covers
full evolution and generation tracing. The K3 evolution clock covers
three generations including initial scoring, excluding genesis and
destruction. No timing threshold is applied.

## Lifecycle

Start with stable size floor(N/8), a single integer gene and a unique
tag per entity. For each single-removal API, use a fresh equivalent
population and delete N/2 entities consecutively at rank N/4, using
the current pointer or a previously recorded ID where appropriate.
This removes the same middle interval. Check every survivor against
the expected order. Batch culling instead removes the last half.
Empty the remainder, refill to N, remove and recreate the last entity
N/2 times with identical ID, destroy the population and start again.

Median milliseconds at N = 10000. Parentheses show T(10000)/T(5000).

| Phase | GCC | MSVC |
|---|---:|---:|
| Create | 0.068 (1.03) | 0.064 (1.41) |
| Grow and fill | 1.69 (2.07) | 1.83 (1.97) |
| Remove by rank | 39.12 (4.37) | 41.05 (3.98) |
| Remove by address | 46.07 (4.03) | 49.27 (3.92) |
| Remove by ID | 19.57 (4.32) | 37.36 (3.90) |
| Batch to half | 55.48 (3.95) | 27.43 (3.94) |
| Empty remaining half | 17.55 (3.93) | 8.82 (3.74) |
| Refill | 0.99 (2.08) | 1.75 (1.99) |
| Reuse last ID | 68.43 (3.94) | 34.36 (3.85) |
| Destroy | 71.01 (3.95) | 35.60 (3.89) |
| Restart including fill | 1.01 (2.11) | 1.76 (2.10) |

At N = 10000, the ID and rank arrays grow from 5004 through 7507 to
11261 slots. The two expansions require four resizes. Cold fill inspects
19997 slots for 10000 free-index searches. Emptying retains both arrays.
Refill needs no array growth, yet it still makes 20019 allocations and
19 frees. Requested payload falls from 790176 to 432360 bytes.
Capacity retention is distinct from a leak.

| Live GAUL payload (bytes) | GCC | MSVC |
|---|---:|---:|
| Initial creation | 80712 | 80680 |
| Full, including peak during fill | 670712 | 670680 |
| After removing half | 610712 | 610680 |
| Empty | 550712 | 550680 |
| Refilled | 670712 | 670680 |
| After destruction | 0 | 0 |

## Where the work goes

| N = 10000 | ID slots inspected | Rank slots inspected | Survivor shifts | Extra null copies |
|---|---:|---:|---:|---:|
| Rank | 37529964 | 0 | 24997500 | 0 |
| Address | 37529964 | 12505000 | 24997500 | 0 |
| ID | 0 | 12505000 | 24997500 | 5000 |
| Batch (tail) | 81269880 | 0 | 0 | 0 |
| Reuse last ID | 100300000 | 0 | 0 | 0 |
| Destroy after reuse | 103117104 | 0 | 0 | 0 |

The rank path calls `ga_get_entity_id` twice per deletion. Address
removal first finds the rank. The ID path knows the slot but still
finds rank linearly. Middle removal shifts N(N−1)/4 surviving pointers.
That accounts for 199980000 logical bytes on x64, or 200020000 with
the ID path's extra sentinel copies. Batch removal already avoids shifts
but performs 10000 ID searches. Reuse takes one probe to reacquire the
slot each time. Releasing it dominates the loop. The measured growth
is consistent with linear filling and quadratic bulk deletion in these
fixtures. Layout affects scan lengths. Logical bytes do not measure
cache misses, DRAM traffic or internal copies by realloc.

## Logging and evolution

OneMax64 uses K1 operators with parents dying, crossover 0.9 and
mutation 0.1. At N = 10000 each run made 67000 evaluations and shifted
570000000 pointers (4.56 GB logical). Final population fingerprints
matched for both levels and both compilers on every paired input.

| Compiler and level | Median ms | ID searches | Rank searches | Callback calls |
|---|---:|---:|---:|---:|
| GCC NONE | 2139.37 | 114000 | 0 | 0 |
| GCC VERBOSE | 3277.81 | 171000 | 57000 | 30024 |
| MSVC NONE | 2688.05 | 171000 | 57000 | 30028 |
| MSVC VERBOSE | 2835.21 | 171000 | 57000 | 30028 |

The paired median increase for verbose logging was 53.21% on GCC
(range 51.60–53.88%) and 5.40% on MSVC (5.05–5.95%). Instrumentation
itself changed silent median time by factors of 1.019 and 2.105,
respectively. These small samples are diagnostic, with no inference
about other CPUs. The largest clean process peaks observed across
all phases were 6586368 and 6279168 bytes respectively.

GCC guards argument evaluation in [the macro](../util/gaul/log_util.h).
On MSVC the [function](../util/log_util.c) receives evaluated arguments
even when logging is disabled. It calls the callback before checking
the level and before formatting its local message buffer. A callback
reading that buffer as a string could therefore access uninitialized
data. The study sink only counts invocations and never reads the buffer.
MSVC also formats enabled output to stdout, redirected to the null
device here. GCC uses its callback path. These timing deltas include
different output work and cannot isolate lookup time alone.

## Failure and lifetime checks

On both platforms a separate process injected failure at initial
population allocation and at each of the two array resizes. Each
printed its allocation diagnostic and exited with status 1. These
are fatal paths. No recovery guarantee was established. Failing the
temporary Merge Sort allocation on 32 reverse-ordered entities preserved
the expected descending result via shuffle sort and all 32 destructors.
The normal lifecycle checks reject repeated destruction, bad ID mappings,
wrong survivor order and nonzero retained GAUL payload after destruction.

Valgrind Memcheck on GCC with N = 1000, seed 12345678, found zero
errors and zero remaining blocks for the clean worker (39955 allocations
and frees) and instrumented worker (39927 each). The fatal children
were excluded. MSVC used the private ledger without an independent
heap checker. The recorded result bundles passed SHA-256 verification
and matched on all 210 cross-platform checkpoints.

## Implications for 0.1855

1. Remove duplicate ID scans and test constant-time reverse lookup.
   Preserve ID reuse, destructor visibility and callback order.
2. Benchmark bulk deletion with known IDs as well as compaction.
   A faster pointer copy alone cannot resolve the tail-culling cost.
3. Guard expensive logging arguments before evaluation and fix callback
   filtering and message initialization on MSVC. Test message contents
   and levels explicitly before using the callback for diagnostics.
4. Evaluate optional capacity trimming separately, including refill cost
   and allocation failures. These data do not justify shrinking on every
   deletion or changing the public allocation-failure contract.
