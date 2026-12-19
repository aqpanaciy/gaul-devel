# K5 · Reproducible trajectories across builds

Library revision `b68a5c1065dc68ff21dd475968bf5fa39677c2ec`.
The [private event worker](../benchmarks/core/trajectory/README.md)
compares a Release control and a Debug candidate from the same commit
on GCC 15.2 under WSL2 and MSVC 19.52 x64 under Windows. This tests
build sensitivity and the comparator before any optimisation. It does
not measure speed. The library, public API and existing v1 reader are
unchanged.

## Protocol and evidence

Run three generations with 100 individuals, seeds 12345678, 12450407
and 12555136. Repeat OneMax and Rosenbrock with 1000 individuals.
Use best-of-two selection, crossover 0.9 and mutation 0.1. Start a
fresh process for each configuration. Capture actual parent choices,
operator products, objective returns, chromosome releases and ranked
populations. At each generation boundary record the complete exposed
state of the active generator. Native snapshots are specific to their
implementation. Only MT19937 uses the portable export interface.

- **Sections 6.2–6.3.** OneMax64 with built-in and MT19937 streams,
  LeadingOnes64, Royal Road 8 on 64 bits and Trap-5 on 65 bits use
  the suite's score functions. MT19937 reuses its five operators.
  In both builds compare the complete initial and final ranked genomes
  and final generator bytes with the normal quality worker at budget
  670. These checks cover full batches without early stopping.
- **K1.** Compare all eight available OneMax population fingerprints
  at 100 and 1000 with seed 12345678, plus the final best genome and
  score for both sizes and all three seeds.
- **K2.** Exercise all six survival policies. Four use OneMax. The best
  set and Pareto set use ZDT3 with two objectives. Compare rank order
  at every boundary, including ties. No custom rank callback is used.
- **K3.** Compare release order, IDs, free-index cursor and reused IDs.
  Confirm the six final OneMax digests against silent K3 evolution.
  The release counter tracks chromosome destructors during evolution
  and local search, excluding final teardown.
- **K4.** Reconstruct ordered population and PRNG fingerprints, sizes
  and call counts for 99 native checkpoints per toolchain. Include
  rejected offspring, parent rescoring, next-ascent hill climbing,
  Rosenbrock 20D and ZDT3 30D. The local search adds a fourth
  post-initial checkpoint. It is labelled 4 in the trace and follows
  three generations.

## Results

| Check | GCC Release vs Debug | MSVC Release vs Debug |
|---|---:|---:|
| Exact complete streams | 45/45 | 45/45 |
| Event records per build | 260649 | 260649 |
| Generation and local boundaries | 183 | 183 |
| Evaluations | 67530 | 67530 |
| Releases | 56433 | 56433 |
| Reused IDs on new offspring | 26550 | 26550 |
| Resumed in a fresh process | 15/15 | 15/15 |
| Deliberate equal-score swaps detected | 3/3 | 3/3 |

See the compact [GCC](benchmark/0.1853/core/k5/gcc/runs.csv) and
[MSVC](benchmark/0.1853/core/k5/msvc/runs.csv) bundles. Full event
archives are generated separately and excluded from Git. SHA-256
digests refer to the uncompressed canonical records so gzip metadata
does not affect comparison.

### First differences

A negative run actually exchanges two adjacent tied members at the
first generation boundary, leaving rank zero and every ranked fitness
unchanged. For seed 12345678 the first difference is event record 977,
generation 1, rank 2, field ID, expected 272 and observed 203. All
three seeds detected the swap on each compiler. Independent tests
also alter nine fields, truncate a stream and compare identical data.

[Cross-compiler comparison](benchmark/0.1853/core/k5/comparison.csv)
found 40/45 exact streams. All 33 binary streams were exact. The five
remaining pairs matched on all structural fields including parent IDs,
ranks, event order, call counts and generator bytes. No tolerance was
applied. There were three differing genome records, 27 differing scalar
fitness records and 27 differing vector records. The same value may
appear in several events.

- In Rosenbrock with 1000 individuals and seed 12450407 the first
  difference was coordinate 0 at mutation, generation 2, ID 3287,
  rank 2821. The binary64 words ended in 6427 and 6428. This
  localises the divergence before objective evaluation.
- For both ZDT3 policies with seed 12450407 the first difference was
  scalar fitness at initial evaluation, ID 351, rank 52. With seed
  12555136 it was generation 1, ID 222, rank 181. The input genomes
  agreed. These comparisons do not attribute rounding to a specific
  library function or establish equivalence for longer runs.

## What continuation restores

At the end of generation 1 the Release worker writes GAUL's population
file with the matching native codec. A private sidecar preserves the
generation offset, call count, problem and generator kind, array
capacity, free cursor, rank-to-ID mapping and generator bytes. Debug
loads the population in a new process, rebuilds the known callbacks
and parameters, restores the mapping and stream and runs two further
generations. Compare the entire prefix and suffix with the uninterrupted
stream, including the shared boundary. Valgrind reported zero errors
and no remaining blocks for a GCC MT19937 save and resume at seed
12345678.

A PRNG snapshot restores random draws only. The population file alone
does not preserve the ID allocator or the application context. The
combined fixture is limited to the five binary configurations above
at N = 100. It cannot restore arbitrary user data, distributed workers,
mid-generation state or a local optimiser. No library checkpoint format
is introduced.

## Contract for future parallel runs

These rules are defined before parallel experiments. The present
collector is sequential and its mutable state must not be shared
across threads.

| Mode | Required invariants | Allowed differences |
|---|---|---|
| Deterministic seeding and serial operators with parallel pure scoring | Same input IDs and genomes, one result per scheduled evaluation, equal scores and vectors on one build, identical ranked survivors and serial RNG state at barriers | Worker assignment, start and completion order, timings |
| Fork or MPI evaluation | Match requests and results by generation, island, entity ID and evaluation ordinal. Check missing or duplicate replies, failures, budgets, ranks and per-island state after the barrier | Process or rank handling a request, transport order and latency |
| Independent streams or nondeterministic scheduling | Record configuration, seed assignment and stream ownership. Enforce valid parents, unique live IDs per island, bounds, counts, migration accounting and objective consistency | Interleaving and, when scheduling affects draws, trajectories. Compare quality over predeclared seed sets separately |

Never reorder a sequential trace to make it match. In parallel,
canonicalise only independent events inside a barrier. Preserve tie
order, dependencies and migration epochs. An unavailable worker stream
must be marked unavailable and excluded from exact-match claims.
