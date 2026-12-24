# Survival and elitism study for 0.1852

Keep the selector experimental in 0.1852. Preserve all six modes, the public
`population` layout and population file format 004. The test executable owns
the prototype. Its private copy of GAUL exposes the existing survival functions
through [probe.c](../tests/survival/probe.c). No installed header, export or
normal build target changes. Do not distribute the study library.

## Where selection happens

In [ga_evolution](../src/ga_optim.c), initial evaluation and ranking happen
before the loop. Each generation records the current size in `orig_size`,
runs crossover and mutation, then adaptation and evaluation. Survival runs
once after those steps and before best/worst reporting and the next
generation hook. At this boundary the prefix [0, orig_size) represents
parents, even if adaptation changed them. The remaining entries are offspring.
The combined array need not be sorted. A selector must run before any
destructive parent filtering. The next iteration resets `orig_size`.

## Survival rules for 0.1852

All six modes maximize fitness by default. A custom `GArank` controls
scalar order. Objective comparisons still maximize each component.
`stable_size` is a target. Survival never seeds replacements to reach it.

| GA_ELITISM suffix | Who can survive |
| --- | --- |
| PARENTS_SURVIVE | All eligible parents and offspring compete for the highest ranks. |
| ONE_PARENT_SURVIVES | Only the first parent competes with offspring. It can lose. |
| PARENTS_DIE | Only offspring compete. No eligible offspring means extinction. |
| RESCORE_PARENTS | Evaluate each parent again once, retain offspring scores and rank the combined pool. |
| BEST_SET_SURVIVE | Protect the first ranked maximum of each objective and fill remaining places by rank. Distinct winners can exceed the target. |
| PARETO_SET_SURVIVE | When above target, retain every nondominated candidate, including ties. The front can be smaller or larger than the target. |

Both set modes retain every eligible candidate at or below target. With
no objectives they use scalar truncation. For valid inputs the default
ranking retains incoming tie order. Custom ranking must provide a
consistent order and callbacks must handle the actual population size.

### Evaluation failure and extinction

- A false evaluator result discards the candidate even if the callback
  wrote a plausible score. A successful evaluation must supply a finite
  scalar above `GA_MIN_FITNESS` and initialize every configured objective.
  The sentinel marks an unevaluated entity on entry. After evaluation,
  scores at or below it are excluded before ranking and objective scans.
  NaNs, positive infinity and invalid vectors are outside this contract.
  Public `ga_genocide_by_fitness` still uses a strict lower threshold.
- Initial filling to a positive target still requires a seed callback.
  A zero-size, zero-target population or an entirely failed initial
  evaluation completes zero generations. Extinction during survival counts
  that generation. There is no best/worst access or next generation hook
  on an empty pool. A singleton may continue with compatible operators.
- Steady-state evolution retains its early-stop return convention. Failed
  children never reach replacement. With no parent to displace,
  `ga_replace_by_fitness` discards the pending child.
- Empty islands skip selection and can receive migrants. If all islands
  are empty, evolution stops. Collective MPI ranks agree on extinction
  and stop requests before the next migration. Use the same generation
  limit on all ranks.

## Historical behavior and changes since 0.1851-0

### Existing behavior at 8628e23

The [fixture](../tests/survival/study.c) tags parents 0–2 with scores 9, 7,
3 and offspring 3–6 with scores 10, 9, 8, 2. Capacity is three except for the
rescore probe, which keeps all seven to observe every score. Vectors are
`(tag, 6 - tag)`. The rows below describe observations, including legacy
defects. Correcting a defect should explicitly update the corresponding test.

| GA_ELITISM suffix | Serial behavior | Surviving tags in rank order |
| --- | --- | --- |
| PARENTS_SURVIVE | All compete. Ties keep incoming order with built-in ranking. | 3 0 4 |
| ONE_PARENT_SURVIVES | Delete all parents except rank zero. That parent still competes and loses when its score is lowered to 7.5. | 3 4 5 |
| PARENTS_DIE | Delete the entire parent prefix before ranking. | 3 4 5 |
| RESCORE_PARENTS | Add 100 through the evaluator to the **offspring** only. | 3 4 5 6 0 1 2 |
| BEST_SET_SURVIVE | The objective scan requires `set[i] == orig_size` after zero initialization. With parents present it skips the scan. Tag 6 wins objective zero but dies. | 3 0 4 |
| PARETO_SET_SURVIVE | Remove dominated entries from the tail until capacity or exhaustion. All seven are incomparable and survive. | 3 0 4 5 1 2 6 |

Ordinary modes retain at most `stable_size` and never replenish shortages.
In particular, removing all parents without offspring can leave no best
entity for subsequent reporting. Serial selection ranks, filters the tail,
then trims. The filter in [ga_core.c](../src/ga_core.c) tests strictly below
`GA_MIN_FITNESS`, so a failed evaluation set to that exact value can survive.
Pareto dominance requires no strictly better objective, so identical vectors
can mark each other dominated. In OpenMP builds the serial routine contains
parallel loops, including an unsynchronized decrement of the Pareto counter.
The original Pareto study used one OpenMP thread.

| Survival routine | Rescored tags | BEST_SET and PARETO_SET |
| --- | --- | --- |
| Serial | 3–6 | See above |
| pthreads | 0–2 | Ordinary scalar cutoff |
| fork, two workers | 0–6 | Ordinary scalar cutoff |
| mp and mpi, both compiled with HAVE_MPI | 3–6 locally | Ordinary scalar cutoff |

Fork starts with parents but refills worker slots through the entire array,
returning scalar fitness through pipes. The four specialized routines cap
before filtering. They handle the two parent-removal modes as in serial.
The mp helper is distinct from OpenMP. The original MPI probes called local
survival functions directly without exercising message transfer.

### Parent rescoring after step 6.3

With `GA_ELITISM_RESCORE_PARENTS`, survival now calls the evaluator once
for each rank in [0, orig_size) before sorting or trimming. Offspring
retain their evaluations. This can change the number of callback calls,
random draws and subsequent generations. A failed evaluation still sets
`GA_MIN_FITNESS`. Step 6.7 excludes this score before ranking.

Serial, OpenMP and the MPI coordinator share the same loop. Fork
uses the parent boundary both to start workers and to refill their slots.
The pthreads implementation already used that boundary. In the example
above the resulting order is 0, 1, 2, 3, 4, 5, 6 across all backends.

The mandatory `survival_rescore_*` cases use zero, one, two, three, five
and seven parents among seven candidates. Two workers exercise idle slots,
full batches and partial refills. Additional cases cover evaluator failure
and trimming to three survivors. The OpenMP build checks team sizes of
two and four inside the evaluator. Optional OpenMP and MPI jobs run the
rescoring cases separately from the full sanitizer suite.

### Objective winners after step 6.4

Serial and OpenMP survival now scan the whole ranked pool for the maximum
of each fitness vector component, regardless of the parent count. The
comparison is strictly greater, so the first maximum in the order returned
by the ranker wins a tie. This includes the existing order of a partially
sorted tail. OpenMP distributes objectives across threads. Each objective
has a private running maximum and a single writer to the result array.

Each winning entity survives once, even if it wins multiple objectives.
When the distinct winners outnumber `stable_size`, all survive. Otherwise
the highest ranked remaining candidates fill the available places. With
no vector objectives, ordinary rank truncation applies. In the example
above tags 3, 0 and 6 survive. Tag 6 has the lowest scalar fitness but
the highest first objective. This change can alter evolution trajectories.

The mandatory serial and OpenMP tests cover negative objective values,
ties, shared winners, excess winners, an empty parent prefix, no trimming
and no objectives.

With seed 23091975 the first visible change in `test_moga` occurs at
generation 7. The test stores absolute errors as vector components.
The selector maximizes them as supplied, independently of the scalar
fitness formula. The Pareto
section of the output is identical. GCC Release with OpenMP and Clang
Debug with sanitizers produced identical 404-line output for the corrected
run, stored in `tests/testout/test_moga_best.out`.

The test-only `--legacy-best` switch uses `GA_ELITISM_PARENTS_SURVIVE`
for the first phase. For this fixture the old objective loop protected
only rank zero, which already survived scalar truncation. This replay
matches the original `tests/testout/test_moga.out` in full. The runner
requires both comparisons and normalizes only CRLF.

### Pareto survival after step 6.5

Serial and OpenMP survival maximize each vector component. A candidate
dominates another if it is at least as good in every objective and strictly
better in at least one. Equal vectors cannot dominate each other, but a
third vector can dominate both. No duplicate removal is implied. Every
nondominated entity survives, even when the front exceeds `stable_size`.
Otherwise the highest ranked remaining entities fill the available places.
With no vector objectives the scalar cutoff still applies.

The unused shared Pareto counter and its unsynchronized decrement have
been removed. Each loop iteration writes only its own domination flag.
The implicit OpenMP barrier completes the read-only scan of the population
before the serial removal pass starts at the tail. The best-set loop from
step 6.4 similarly assigns a single writer per objective.

The mandatory duplicate and front tests compare survivor IDs, rank order
and destruction counts with one, two and four OpenMP threads. They cover
equal vectors, improvement on either axis with a tie on the other, strict
dominance, incomparable extremes and a seven-member front at target size
three.

### Common survival rules after step 6.6

All six modes use `gaul_select_survivors` on the population owner after
evaluation and any parent rescoring. Removing ineligible parents, ranking,
filtering and selecting objective winners or the Pareto front now follow
the same order for every backend. With zero objectives both set modes
retain the scalar cutoff. The order of concurrent evaluations can vary.
The equivalence tests use deterministic evaluators and compare the actual
sequence of calls to the rank callback.

Forked evaluators return the scalar and every objective. The owner drains
the pipe before waiting for the child. MPI pairs each scalar with the
vector from the same worker. Rank zero evaluates the parent prefix locally
for rescoring. Baldwinian adaptation copies the adult's objectives with
its scalar score. Migrants retain their vectors on local and MPI islands.

Call `ga_evolution_mp` on all ranks to distribute evaluation and receive
the final ordered population on each rank. Alternatively call
`ga_evolution_mpi` on rank zero with `ga_attach_mpi_slave` on the workers
and `ga_detach_mpi_slaves` on rank zero when finished. Use the same GAUL
build, fixed-length chromosome representation and objective count on
all ranks. The MPI messages changed. Saved population files did not.
The separate forked island entry point remains an unimplemented stub.

### Steady-state replacement

For the 0.1853 operators, see the [selection table and examples](public-api.md#steady-state-replacement).
The following describes the 0.1852 fitness policy.

`ga_evolution_steady_state` calls `GAreplace` separately for evaluated
children. It mutates the population and returns no survivor list.
[ga_replace_by_fitness](../src/ga_replace.c) accepts a child whose fitness
equals or exceeds that of the last ranked parent. It swaps the two, then
moves the child ahead of strictly weaker parents. Earlier equal scores
retain their order. The child's original slot now holds the displaced
parent. For a rejected child that slot still holds the child itself.

Before step 6.2 an accepted child triggered deletion at `orig_size - 1`,
which could discard a fitter parent or the accepted child. The corrected
routine always deletes the child's original slot. With parents 9, 7, 3
and child 10, the result changes from 10, 9, 3 to 10, 9, 7. This can
change steady-state trajectories even with an unchanged random seed.

`survival_replace_serial` is mandatory in both CTest modes. It checks
children scoring 10, 8, 7, 3 and 2, including replacement on a tie with
the weakest parent. A further case processes four pending children out of
order and checks the parent prefix, pending ranks, ID slots and destruction
counts after each replacement.

## Experimental callback contract

[policy.c](../tests/survival/policy.c) exercises a single selection boundary.
There is no new evolution entry point.

1. With no selector, invoke the original serial routine directly. This
   preserves parent removal, reevaluation, partial sorting and custom rank
   calls. The test compares ordered comparison pairs and destructor calls
   for a custom rank against a direct invocation.
2. With a selector, replace survival only for PARENTS_SURVIVE with scalar
   `ga_rank_fitness`. Require a nonempty population, positive target,
   valid parent boundary and finite scores strictly above the failure
   sentinel. Reject unsupported inputs before calling the selector.
3. Pass an immutable copy in incoming order with fitness, parent flag and
   a key containing the live population ID and entity slot. The application
   owns the context. Borrow all arrays only for this call. No reevaluation,
   mutation, reentry or concurrent access to this population is allowed.
   A trusted C callback must respect the output capacity.
4. Return exactly `min(size, stable_size)` distinct live keys in the supplied
   buffer, or decline with a negative count. Validate the entire answer first.
   Reject missing entries, wrong counts, duplicates, foreign owners, invalid
   indices and vacant slots. On rejection or scratch allocation failure
   return false with the population intact. The caller must handle failure
   before continuing evolution. Context side effects cannot be undone.
5. GAUL retains ownership. Dereference excluded ranks in descending order
   so rank compaction cannot invalidate pending indices. GAUL releases user
   data, fitness vectors, chromosomes and entity storage. Sort survivors
   using the existing ranker. Nomination order has no effect on ties.
   The trial selects the best three (3, 0, 4) and, separately, the three
   best offspring (3, 4, 5), nominating both sets in reverse order.

## Integration constraints

- Keys expire on return. Slots and population IDs can be reused. A live
  clone can have the same slots as its source, which the rejection test
  exercises. Cloning copies rank, replacement and elitism settings, resets
  fitness dimensions in the empty clone and may share population data.
  Avoid hiding a selector in that data. Bind a context per run or island.
- [ga_io.c](../src/ga_io.c) uses function lookup IDs for existing operators.
  Never persist addresses, runtime keys or contexts. Rebind explicitly after
  loading. For a future public API prefer a separate versioned options
  argument on a new entry point. Adding a field to the exposed population
  would require a separate ABI migration, client rebuilds, clone and
  initialization rules and compatibility tests for old files and binaries.
- Run selection once on the population owner after joining workers or
  gathering results. Forked workers cannot update owner memory. MPI workers
  must exchange data only. Define error propagation before collective work
  resumes. Island evolution needs a separate owner and context per island.
- Before promotion decide which entities to rescore, define failure and
  empty-pool handling, settle objective ties and overflow beyond capacity,
  and test full seeded runs across backends. Benchmark the trial's repeated
  ID lookups and rank compaction, both potentially quadratic.

## Regression cases for 0.1852

`survival_contract` characterizes the original routines. It also checks
both outcomes for the single eligible parent and pins the order of 15
custom rank calls and four removals. Separate tests check the intended
outcome first. Digits below are fixture tags in rank order, independent of
the runtime slot IDs. Each test checks both mappings and counts chromosome
destructions before and after extinction.

| Test suffix | Observed at 0d7bf31 | Required |
| --- | --- | --- |
| replace_serial | 302 | 301 |
| rescore | 3456012 for serial/mp/mpi, 3045126 for fork, 0123456 for pthreads | 0123456 with one call per parent and none for offspring |
| best | 304 | 306 |
| duplicates_serial | 304 | 3026 |
| front | 3045126 for serial, 304 for specialized routines | 3045126 |

The duplicate case uses two copies of (2, 2), incomparable extremes
(4, 1) and (1, 4), and dominated points including (2, 1). The rescore
case counts actual calls per tag, including reports over a separate pipe
from forked evaluators, and checks their effect on fitness.

The original strict GCC run with pthreads, fork and MPICH failed 15 of
18 tests. All current survival tests are mandatory. The sanitizer,
OpenMP and MPI jobs write `reports/survival.xml`.

[Full generation tests](../tests/survival/evolution.c) check all six modes
with the default and custom rankers against explicit survivor orders and
a serial run. They check the scores, vectors, owner IDs, callback trace
and evaluation ranges. The best-set case includes a 128 KiB vector.
The island case retains all six incomparable or equal vectors after
migration at a target size of three. Both MPI tests start three ranks.

## Release checks for step 9

GCC Release with S-Lang on Linux was compared directly with a fresh build
of `v0.1851-0`. Use [capture.py](../tests/baseline/capture.py) against both
installed prefixes and compare `trace.txt` and `onemax_mt19937.txt` with
`cmp`. Both files matched byte for byte, including the score and 64 bits
at every generation from 0 to 100 with seed 12345678. The eight golden
tests in [run_tests.py](../tests/run_tests.py), including both Simplex
runs, and both S-Lang logs also matched the tag exactly.

The corrected best-set run first differs from the tag at generation 7
as described above. Its Pareto phase still matches. The scalar replay
matches the entire tag output. During step 6.7, rejecting the sentinel
exposed a collision in `test_moga`. Negative drift below the default
`DBL_MIN` allele bound can wrap a coordinate to `DBL_MAX`. The linear
term can then produce exactly `-DBL_MAX` for a successful evaluation.
In the instrumented Linux run this happened 893 times across the two
phases. The fixture moves only this finite endpoint one representable
step toward zero with `nextafter`. The objectives and both 404-line
reference files are unchanged.

For release acceptance, repeat the standalone tests below and the strict
regressions on the candidate. A matching seed cannot guarantee the old
trajectory when a failed candidate was retained, parent evaluations or
steady-state replacements changed, or objective winners and ties were
lost. Parallel callbacks that consume shared randomness can also depend
on scheduling. Rebuild all MPI peers before replay.

## Replay

From the repository root, use a fresh build directory per configuration.

```sh
cmake -S tests/survival -B build/survival -G Ninja -DCMAKE_BUILD_TYPE=Release -DGAUL_BUILD_EXAMPLES=OFF
cmake --build build/survival --target survival_study
ctest --test-dir build/survival -R '^survival_' --no-tests=error -V
```

For the OpenMP race check on Linux with LLVM 21, use Clang, ThreadSanitizer
and Archer together. The fixtures call `ga_init_openmp()` explicitly because
they bypass the genesis functions. Confirm that Archer reports detecting
the instrumented application in the verbose output.

```sh
CC=clang CXX=clang++ CFLAGS="-fsanitize=thread -fno-omit-frame-pointer -g" \
  cmake -S tests/survival -B build/tsan -G Ninja -DCMAKE_BUILD_TYPE=Debug \
  -DGAUL_OPENMP=ON -DGAUL_PTHREADS=OFF -DGAUL_FORK=OFF -DGAUL_BUILD_EXAMPLES=OFF
cmake --build build/tsan --target survival_study
OMP_TOOL=enabled OMP_TOOL_LIBRARIES=/usr/lib/llvm-21/lib/libarcher.so \
  ARCHER_OPTIONS=verbose=1 TSAN_OPTIONS=ignore_noninstrumented_modules=1:halt_on_error=1 \
  ctest --test-dir build/tsan -R '^survival_(best|duplicates|front|evolve)_' --no-tests=error -V
```

For the Linux sanitizer run use the following environment before configuring
a fresh Debug build and running the same target and test.

```sh
export CC=clang CXX=clang++
export CFLAGS="-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer"
export ASAN_OPTIONS=detect_leaks=1:halt_on_error=1 UBSAN_OPTIONS=halt_on_error=1
```

For MPICH add `-DGAUL_MPI=ON -DMPI_C_COMPILER=/usr/bin/mpicc.mpich
-DMPIEXEC_EXECUTABLE=/usr/bin/mpiexec.mpich` to the configure command.
For Open MPI use its matching compiler and launcher in a new build tree.

The study passed with Clang Debug under ASan/LSan and UBSan, GCC Release
with `-DGAUL_MPI=ON -DMPI_C_COMPILER=/usr/bin/mpicc.mpich`, MSVC Release
x86 and x64, and MinGW-w64 Release x64. Linux included pthreads and fork.
Windows ran the serial cases. The standalone project has its own CTest suite.
