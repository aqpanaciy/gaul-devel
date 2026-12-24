# Sequential particle swarm optimisation for GAUL

## Scope and status

GAUL 0.1852 provides a bounded, single-objective search on real vectors.
The [sequential kernel](https://github.com/aqpanaciy/gaul-devel/blob/master/src/ga_pso.c) implements the step 8.1 contract.
The [study](https://github.com/aqpanaciy/gaul-devel/blob/master/docs/pso.md) and its archived outputs remain the experimental reference.

Use a separate opaque context per swarm. The caller supplies the objective
directly, without a population, chromosomes or a fitness sign conversion.
The public declarations live in `src/gaul.h` with C linkage and
link through `GAUL::gaul`. Existing GAUL types and save formats stay intact.

## Run the examples

From a source checkout, use a fresh build directory. These commands
use Ninja and a single configuration.

```sh
cmake -S . -B build/swarm-demo -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build/swarm-demo --target pso_sphere pso_fit pso_hybrid
ctest --test-dir build/swarm-demo -R '^pso_(sphere|fit|hybrid)$' --output-on-failure
build/swarm-demo/pso_sphere
build/swarm-demo/pso_fit
build/swarm-demo/pso_hybrid
```

From an extracted development package, run the following commands
from the directory containing `bin`, `include`, `lib` and `share`.
The standalone project locates the enclosing package. On Windows,
use a matching developer prompt and append `.exe` to program names.

```sh
cmake -S share/doc/GAUL/examples -B demo -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build demo
demo/pso_sphere
demo/pso_fit
demo/pso_hybrid
```

### Minimise with the defaults

[Sphere](../examples/pso_sphere.c) searches for the minimum of
`x*x + y*y` on [-5, 5] by [-2, 2]. The known solution is (0, 0)
with loss zero. Pass NULL for the options to get Classic and a private
built-in stream seeded with zero. The 10,000 calls include the initial
40 evaluations and 249 movement sweeps. Inspect the printed coordinates
and loss after destroying the context. The caller owns both copies.

### Fit a line and resume a paused swarm

[Line fitting](../examples/pso_fit.c) uses Selected, MT19937 with seed
42, reflection and optional partial restarts. The objective receives the
five observations through `userdata`. For each proposed slope and intercept
it returns the negative sum of squared residuals. Maximising this score
recovers a slope near 2 and an intercept near -1. A score of at least
-1e-12 meets the target. A zero restart count is valid when the swarm
reaches the target before satisfying both stagnation conditions.

1. The progress callback returns zero after evaluation 27. The initial
   pass used 20 calls, so seven particles have moved. The driver returns
   `GA_PSO_CANCELLED`, and the application reads the current score.
2. On the same context, `ga_pso_step` finishes the sweep in 13 more
   calls unless it hits the target first. The callback pauses only once.
3. Subtract the cumulative evaluations from 20,000 before calling
   `ga_pso_run` again. A target hit ends the search immediately.
   A zero `first_hit` means the target was still unmet at the budget.

When adapting this example, keep the samples alive until destruction.
If fewer calls remain than the unfinished pass needs, use `ga_pso_run`
with that remainder instead of `ga_pso_step`. For a deterministic
objective compare repeated runs on the same build. The last digits and
the first hit can differ across floating-point implementations.

## Local search and PSO hybrids (0.1853 development)

The [C example](../examples/pso_hybrid.c) evaluates the swarm once, then
splits 1,000 Hill Climbing evaluations into blocks of 37 and 963. The
standalone search spends one extra call to score the same starting point.

```c
/* Resumable local search. See docs/pso-api.md. A positive step is in
 * coordinate units. NULL options select minimisation and built-in seed 0. */
typedef struct ga_local_context ga_local_context;
typedef enum { GA_LOCAL_SIMPLEX, GA_LOCAL_HILL } ga_local_method;
typedef struct {
    double target;
    int use_target;
    uint32_t seed;
    ga_pso_direction direction;
    ga_pso_generator generator;
    ga_pso_progress progress;
} ga_local_options;

ga_pso_status ga_local_create(ga_local_context **out, size_t dimensions,
                                       const double *lower, const double *upper,
                                       const double *start, ga_local_method method,
                                       double step, ga_pso_objective objective,
                                       void *userdata, const ga_local_options *options);
ga_pso_status ga_local_run(ga_local_context *ctx, uint64_t evaluations);
ga_pso_status ga_local_get_result(const ga_local_context *ctx,
                                           ga_pso_result *result,
                                           double *position, size_t capacity);
void ga_local_destroy(ga_local_context *ctx);

/* Between complete passes only. Reuse the evaluated leader and charge
 * each new objective call to the swarm's cumulative evaluation count. */
ga_pso_status ga_pso_refine(ga_pso_context *ctx, ga_local_method method,
                                     double step, uint64_t evaluations);
```

### Standalone search

Create one context per search. Supply nonzero dimensions, finite ordered
bounds with finite widths, an in-bounds start, a finite positive step in
coordinate units and an objective. Creation copies the arrays and options,
borrows userdata and performs no evaluations. On failure a valid output
slot receives NULL. NULL options or zero initialisation select minimisation,
the built-in stream with seed zero, no target and no progress callback.
Set use_target to 1 for a finite inclusive target. Use the same callback
signatures, lifetime and non-reentrancy rules as for a swarm.

Each run grants additional calls. The first call scores the start. Every
probe counts, including duplicate points. A zero budget leaves a live
context unchanged. Get the best score and counters plus a copy of the
best point in a buffer of at least dimensions doubles. Before a valid
score the getter returns GA_PSO_EMPTY. Swarm passes and restart counts
stay zero. Destroy the context when finished. Destroying NULL is safe.

* GA_LOCAL_HILL cycles through axes starting at 1 modulo the dimension.
  Each signed step starts positive. Strict improvement grows its magnitude
  by 1.2 up to max(1, step). A miss reverses direction. Two consecutive
  misses on that axis halve the magnitude down to min(1e-10, step).
  This method consumes no random numbers and uses linear storage.
* GA_LOCAL_SIMPLEX uses bounded Nelder-Mead with quadratic storage. For
  each of the other d vertices, sample each coordinate uniformly within
  one step of the start, intersected with its bounds. Reflection, expansion,
  contraction and shrink use factors 1, 2, 0.5 and 0.5. The private built-in
  or MT19937 stream leaves global random_* state untouched. These resumable
  methods leave the legacy search functions intact. In particular, results
  of ga_simplex_double from study 8.1 do not predict this method's trajectory.

Both methods clip trial points even if the swarm uses reflection. Clipping
can produce coincident vertices. There is no implicit convergence stop or
restart. A run can pause inside initialisation, expansion or shrink. All
pending work is retained in memory. A finite score updates the strict
record before the target test, which takes precedence over progress.
GA_PSO_CANCELLED resumes at the next probe. Target, bad score, numerical
error and counter overflow are terminal as in PSO. An invalid score counts
as a call and leaves the last valid record available.

### Refining a swarm

Call ga_pso_refine after the initial pass or between complete passes.
A partial pass returns GA_PSO_INVALID. The swarm owns one local context,
inherits the objective and options and seeds a separate local stream with
the swarm's seed and generator. The leader is already scored. Each new
call consumes the shared evaluation budget and uses the swarm's cumulative
indices for progress, best evaluation and first hit. Refinement leaves
pass counts, particles, velocities, personal records and swarm RNG intact.
A strict improvement updates the global record and the next pass's guide.

The same method and step resume pending work, including after a swarm
pass without a new record. A better swarm record, a method switch or a
different step starts a fresh search from the current leader. A zero
budget validates the request without switching. Allocation failure leaves
the previous search usable. Read the result and destroy the swarm through
the ordinary PSO functions. Neither context supports disk snapshots.

## Swarm declarations

```c
typedef struct ga_pso_context ga_pso_context;

typedef enum {
    GA_PSO_OK = 0, GA_PSO_TARGET, GA_PSO_CANCELLED, GA_PSO_EMPTY,
    GA_PSO_INVALID, GA_PSO_NO_MEMORY, GA_PSO_OVERFLOW,
    GA_PSO_BAD_SCORE, GA_PSO_NUMERIC_ERROR
} ga_pso_status;

typedef enum { GA_PSO_CLASSIC, GA_PSO_SELECTED } ga_pso_profile;
typedef enum { GA_PSO_MINIMIZE, GA_PSO_MAXIMIZE } ga_pso_direction;
typedef enum { GA_PSO_BUILTIN, GA_PSO_MT19937 } ga_pso_generator;
typedef enum { GA_PSO_CLAMP, GA_PSO_REFLECT } ga_pso_boundary;
typedef enum { GA_PSO_NO_RESTART, GA_PSO_PARTIAL, GA_PSO_ELITE, GA_PSO_JUMP } ga_pso_restart;

typedef struct {
    double best_value;
    uint64_t evaluations;
    uint64_t sweeps;
    uint64_t best_evaluation;
    uint64_t first_hit;
    uint64_t restarts;
    uint64_t replacements;
} ga_pso_result;

typedef double (*ga_pso_objective)(const double *position,
                                   size_t dimensions, void *userdata);
typedef int (*ga_pso_progress)(const ga_pso_result *result, void *userdata);

typedef struct {
    size_t particles;
    double inertia;
    double cognitive;
    double social;
    double velocity_limit;
    double target;
    int use_target;
    uint32_t seed;
    ga_pso_direction direction;
    ga_pso_generator generator;
    ga_pso_boundary boundary;
    ga_pso_restart restart;
    ga_pso_progress progress;
} ga_pso_options;

GAULFUNC ga_pso_status ga_pso_defaults(ga_pso_options *options,
                                       ga_pso_profile profile);
GAULFUNC ga_pso_status ga_pso_create(ga_pso_context **out, size_t dimensions,
                                     const double *lower, const double *upper,
                                     ga_pso_objective objective, void *userdata,
                                     const ga_pso_options *options);
GAULFUNC ga_pso_status ga_pso_run(ga_pso_context *ctx, uint64_t evaluations);
GAULFUNC ga_pso_status ga_pso_step(ga_pso_context *ctx);
GAULFUNC ga_pso_status ga_pso_get_result(const ga_pso_context *ctx,
                                         ga_pso_result *result,
                                         double *position, size_t capacity);
GAULFUNC void ga_pso_destroy(ga_pso_context *ctx);
```

## Initialisation and ownership

Call `ga_pso_defaults` before overriding individual fields. Profiles
initialise values once. They do not override subsequent changes.

| Field | Classic | Selected |
|---|---:|---:|
| particles | 40 | 20 |
| inertia | 0.7298 | 0.7298 |
| cognitive | 1.49618 | 2 |
| social | 1.49618 | 1 |
| velocity_limit | 0.2 | 0.5 |

Both profiles minimise, use the built-in generator with seed 0, clamp
overshoots, disable restarts and target stopping, set target to
zero and progress to NULL. Passing NULL options to create selects Classic.
Use explicit MT19937 to compare with the research runs.

- Require a non-null output slot, objective and two arrays of at least
  `dimensions` doubles. Both dimensions and particles must be positive.
  Partial restart requires at least four particles. No study array limit
  applies. Require finite, strictly ordered bounds and finite widths.
- Require finite nonnegative inertia and acceleration coefficients,
  a finite velocity limit in (0, 1], valid enumerators, use_target of
  zero or one and a finite enabled target. Reject invalid arguments with
  GA_PSO_INVALID. A zero seed is valid.
- Create copies the options and bounds and owns the swarm, scratch space
  and RNG. It invokes neither callback. Initialise the output slot to NULL
  on failure when supplied. Check all allocation sizes before multiplying
  or adding. Return GA_PSO_OVERFLOW on size overflow and GA_PSO_NO_MEMORY
  on allocation failure, freeing any partial construction.
- The application owns callback code and optional userdata for the context
  lifetime. Each callback receives the same userdata. Callback inputs are
  read-only and valid only during that call. Do not re-enter or destroy the
  same context from a callback. Serialise access to each context.
  Destroy releases the context once and accepts NULL.
- Get_result requires distinct writable result and position buffers.
  Capacity counts doubles and must be at least dimensions. Copy the best
  vector and statistics on success. Return GA_PSO_EMPTY before the first
  finite score. Leave both outputs unchanged on failure. Reading a result
  never consumes random numbers or advances the search.

## Evaluation and stopping

Initialisation evaluates each starting point once in particle order.
It is a separate pass and counts as zero completed movement sweeps.
A movement sweep evaluates one candidate per particle. Elite and Jump
can substitute a full restart pass as described below. A successful
step finishes the current pass, starting a new pass only when already
at a boundary. The first step on a fresh context thus costs N evaluations.

Run accepts an **additional** objective-call budget. Zero is a no-op on
a live context. Both drivers may stop in mid-pass. Retain the particle
cursor, frozen guide, pending replacements and RNG state. For N = 20,
run(7), step(), run(23) consume 7, 13 and 23 calls and leave one
completed sweep plus three updates. With deterministic callbacks the
result and next update must match run(43).

| Event | Return and next call |
|---|---|
| Pass or requested budget completed | GA_PSO_OK. Continue at the next particle. |
| Enabled target met | GA_PSO_TARGET. Success is terminal. |
| Progress callback returns zero | GA_PSO_CANCELLED. Resume on the next driver call. |
| Objective returns NaN or infinity | GA_PSO_BAD_SCORE. Count the call, discard its score and stop permanently. |
| Nonfinite internal arithmetic | GA_PSO_NUMERIC_ERROR. Stop before invoking the objective on an invalid point. |
| Counter would wrap | GA_PSO_OVERFLOW. Stop before the offending operation. |

A terminal driver status repeats without new calls. Get_result can still
retrieve the last finite best and current counters. Invalid arguments
never advance the search. No internal time limit is required. Applications
can check a clock in progress or between calls.

Count evaluations from one, including initialisation and replacements.
Record strict improvements only. Keep the earliest best on ties and
report its one-based best_evaluation. Commit completed sweep statistics
before testing the inclusive target (≤ for minimum, ≥ for maximum).
Set first_hit to that evaluation or zero if absent. A hit takes priority
over cancellation and budget exhaustion. Otherwise invoke progress once
after each finite evaluation, including the last in a budget. A nonzero
return continues. Never invoke progress after a failed score.

## Update and replay rules

1. Generate initial positions first, then velocities, in particle-major
   order with increasing axes. For width W draw positions uniformly in
   the box and initial velocities as 0.2 W times (2u − 1). The configured
   velocity limit applies from the first movement update.
2. Freeze the best position at the start of each movement sweep. For each
   component draw independent r1 then r2. Use
   `v = inertia*v + cognitive*r1*(personal-x) + social*r2*(guide-x)`.
   Clip to ±velocity_limit times W. Update personal and reported bests
   immediately. Only the next sweep sees a new guide.
3. On strict overshoot, Clamp sets the coordinate to the crossed endpoint
   and velocity to zero. Reflect mirrors the overshoot inward and reverses
   velocity. The cap allows a single reflection. Landing exactly on an
   endpoint preserves velocity. Keep all callback coordinates in bounds.
4. Each context owns a private stream seeded by the specified 32-bit
   value. The built-in option uses the same seed expansion and word
   recurrence as random_seed and random_rand on private state. Map a
   32-bit word to [0,1) by dividing by 2^32. MT19937 uses
   ga_mt19937_uniform. Never seed, advance or temporarily swap the
   application's global random state. Interleaving contexts must not
   change their results. Require exact replay on the same build with
   identical inputs and deterministic callbacks. Cross-platform floating
   point identity is outside this guarantee.

## Elite and Jump (0.1853 development)

Select GA_PSO_ELITE or GA_PSO_JUMP in options.restart before creation.
Both require at least two particles. Classic and Selected still default
to GA_PSO_NO_RESTART. Existing option and result layouts are unchanged.

```c
ga_pso_status ga_pso_set_restart_limits(ga_pso_context *ctx,
                                                 uint64_t stagnation,
                                                 double relative_gain,
                                                 uint64_t probes);
ga_pso_status ga_pso_get_jump_counts(const ga_pso_context *ctx,
                                              uint64_t *probes, uint64_t *accepted);
```

For example, after setting `options.restart = GA_PSO_JUMP` and creating
the swarm, call `ga_pso_set_restart_limits(ctx, 10000, 1e-6, 2000)`.
These are the Jump defaults. Elite uses zero probes. Configuration is
optional and only valid before the first evaluation of these modes.
Supply a positive stagnation window in evaluations, a finite relative
gain in [0,1), and a positive probe count for Jump or zero for Elite.
Invalid settings return GA_PSO_INVALID without changing the limits.

After initialisation or a full refresh, record the current best and the
evaluation count. Before the next movement pass, compare the all-time
best with this reference. A strict gain greater than relative_gain times
the absolute reference value moves the reference to the current best
and the clock to best_evaluation. This works for either direction,
including negative scores and zero. Local evaluations count as well.
If at least stagnation calls have elapsed since the clock, the next
pass is a full restart. No spread test is applied.

1. Clear the cached local search and count one restart on the first
   evaluation. Jump first probes a copy of the all-time best, replacing
   one coordinate uniformly over its bounds. Cycle from axis zero,
   accepting strict improvements immediately. Complete the configured
   series even after a successful probe unless a stopping rule applies.
2. Evaluate the resulting elite in slot zero, then N-1 fresh uniform
   points. All N particles get new velocities and personal records.
   Retain the global best and continue the existing random stream.
   Count only fresh slots as replacements. Refreshing does not increment
   movement sweeps. The next movement pass uses the updated guide.
3. Each probe and each refresh slot costs one call, including the elite.
   A step completes the pending pass, including any remaining probes.
   A new restart step can therefore cost probes + N calls. For a strict
   budget, pass the available remainder to ga_pso_run. It can stop after
   any call and resume without replaying it. Refinement is invalid during
   a restart, including between its last probe and the elite evaluation.

Query cumulative attempted and accepted probes using two distinct
non-null output pointers. Both are zero for other modes. A bad score
counts as an attempt but cannot be accepted. Normal target, cancellation,
error and overflow rules apply. See the [paired comparison](https://github.com/aqpanaciy/gaul-devel/blob/master/docs/pso-full-restarts.md)
for the cost of probes on separable and coupled objectives.

## Optional partial restart

Use the [diversity study](https://github.com/aqpanaciy/gaul-devel/blob/master/docs/pso-diversity.md) with direction-independent
progress. After initialisation and every 100 completed sweeps remember
the best value for the next window. At the end of each window, require
both conditions below to schedule replacement.

- RMS deviation from the per-axis swarm centroid, normalised by each
  axis width before averaging squares across particles and axes, is
  strictly below 0.001.
- The absolute change in best value is at most 0.0001 times the absolute
  previous best. At zero require no change. An enabled target already
  stops the search. No known optimum is required.

Protect the first particle with the best personal record. Select the
worst floor(N/4) other personal records, breaking ties by increasing
particle index. In the next sweep replace each selected particle in
its normal slot. Use the two scheduled draws per axis for a new position
and initial velocity, discard its personal record and evaluate once.
Keep the frozen guide. Count a restart on the first replacement evaluated
in that sweep and count each replacement evaluation separately. Pending
work consumes no budget. Do not reselect on resume.

## Context and stream verification

The installed [pso_context client](https://github.com/aqpanaciy/gaul-devel/blob/master/tests/consumer/pso_context.cpp)
compares every objective input and all progress fields against a continuous
run. It uses exact comparisons within each build.

- For each generator, interrupt a 20-particle swarm after each of the
  first 60 evaluations in separate runs. Also test a fresh context.
  Inspect the result, request zero calls, finish the pass with step and
  continue to 80 calls. A separate case pauses between two replacements
  in the same restart.
- For seeds 0, 1, 23091975 and 4294967295, reconstruct starting points
  and the first inertial sweep of 257 particles in three dimensions.
  The reference uses public random_rand words for the built-in generator
  and two words from C++ std::mt19937 for each MT19937 uniform.
- Run every ordered pair of generators separately, interleaved and in
  two threads with one context per thread. Each swarm makes 4,096 calls.
  The global generator must remain uninitialised. In a separate check
  the objective draws from a seeded global stream. Only the objective's
  draws may change that stream, and they must not affect swarm movement.
- Check first hits before cancellation and budget exhaustion, including
  hits on pass boundaries. Check failures on nonfinite scores, retention
  of the last finite best and unchanged output buffers on read errors.

These checks concern live contexts. Recreating a swarm from its seed
starts a new run. The API does not serialize a paused swarm.

## Contract and regression tests

The installed [pso_regression client](https://github.com/aqpanaciy/gaul-devel/blob/master/tests/consumer/pso_regression.c)
minimises a shifted quadratic on three intervals of different widths.
A second swarm maximises the negative of that function with the same
seed. Exercise all eight combinations of profile, generator and boundary
policy. The two searches must visit identical points on the same build.

The client records the first strictly best point independently, rescores
each returned vector and checks the counters after every evaluation.
Each pair must reach a loss of at most 1e-10 within 20,000 calls for
seed 42 and stay stopped. This is a regression bound for this fixture,
not a convergence guarantee for other objectives.

The standalone [pso_failures test](https://github.com/aqpanaciy/gaul-devel/blob/master/tests/pso/failures.c) compiles
private copies of the PSO and MT19937 sources. It fails each allocation
in turn for both generators, checks cleanup and retries creation. It
also advances the evaluation counter to one below UINT64_MAX. The last
representable evaluation must succeed. The next evaluation must report
terminal overflow without calling the objective or changing the best.
No test hooks are exported by the shared library.

From the source root, run the installed clients and isolated checks
under Clang with a fresh output directory.

```sh
CC=clang CXX=clang++ ASAN_OPTIONS=detect_leaks=1 UBSAN_OPTIONS=halt_on_error=1 python3 ci/verify.py Debug --sanitize --out build/pso-sanitize
```

The sanitizer job writes the isolated test results to `reports/pso.xml`
under the output directory. It includes the fault tests and comparisons
against the local [boundary](https://github.com/aqpanaciy/gaul-devel/blob/master/docs/pso-boundaries.md) and
[restart](https://github.com/aqpanaciy/gaul-devel/blob/master/docs/pso-diversity.md) studies.
The required `pso_coupled` test validates the archived matrices and results
and repeats nine configurations on the current build. For the separate 240-run replay
against archived GCC results, see [tests/README](../tests/README).

## Integration and compatibility

The GCC Release job compiles the archived replay client against the
installed library. It checks all 240 Classic MT19937 trajectories for
Sphere and Rosenbrock. This exact comparison applies to the reference
build. On other platforms the installed clients compare deterministic
runs within a build. The three examples also run against the legacy Win32
DLL and the Autotools libraries.

Local checks against the 0.1851 compatibility baseline covered Linux
CMake, Linux Autotools, MSVC x86 and x64, and MinGW-w64 x64. MinGW uses
its own pre-PSO candidate because the original release had no MinGW
package. The comparison accepted the six PSO exports alongside the two
ACO exports. Existing structure layouts and recorded trajectories
matched. Within each ABI, unchanged client binaries read the original
population, entity, built-in generator state and MT19937 records with
both libraries. This check covers existing GAUL formats. A PSO context
has no persistent representation.

To repeat the comparison, follow the capture and replay instructions
in `docs/public-api.md` in the source tree.

## Implementation acceptance

- Test both profiles, both directions, ties, exact endpoints, independent
  axis widths, single-particle search and dimensions above 40. Compare
  the MT19937 update order with the [prototype](https://github.com/aqpanaciy/gaul-devel/blob/master/tests/pso/study.c).
- Split budgets inside initialisation, movement and replacement. Check
  first hits, cancellation, zero budgets, terminal calls, short buffers,
  allocation overflow, nonfinite values and cleanup under sanitizers.
- Interleave two swarms and verify the global generator before and after
  each run. Include the first private built-in words and an MT19937
  replay, with neither stream depending on the other.
- Check installed C and C++ clients, shared-library exports, the function
  inventory, both build systems and existing saved-data regressions.
  Keep the prototype available for independent comparisons.

Local solver hooks, Elite and Jump, parallel evaluation, multi-swarm
search and state serialisation are outside this first contract.
