# Public headers for GAUL 0.1853 (development)

Include `<gaul.h>` from C or C++. With the CMake installation, link to
`GAUL::gaul`. This supplies the platform configuration, DLL import settings
and libraries for enabled features. With Autotools, link the libraries shown
in the [function inventory](https://github.com/aqpanaciy/gaul-devel/blob/master/tests/consumer/api.tsv). Neural networks use
libnn_util, utilities use libgaul_util and evolutionary algorithms use libgaul.

## Header ownership

* `src/gaul.h` declares the callbacks, open structures and evolutionary API,
  including evolution drivers, chromosomes, bit strings, searches, similarity
  and S-Lang registration. Previous algorithm headers include this header.
  Each function has one declaration. The old `gaul/ga_search.h` supplies
  historical macros such as ALPHA and BETA only. Include it explicitly to
  avoid exposing those macros to every client.
* The utility headers under `gaul/` own their declarations and support
  direct inclusion with C linkage. The umbrella includes those headers,
  including `nn_util.h`, `timer_util.h` and `mt19937.h`. Use the narrow
  headers when only one utility is needed.
* `gaul/ga_core.h` and `gaul/ga_qsort.h` still declare library helpers.
  Code relying on accidental visibility of `gaul_population_fill`,
  `sort_population` or `ga_qsort_test` must explicitly include their header.
  These helpers have no Windows DLL exports. Use `ga_population_sort`
  for public sorting.
* The generated configuration and Windows configuration select the ABI.
  Keep clients within a single toolchain, architecture and feature set.
  In particular MSVC x64 and MinGW-w64 x64 have different population sizes.

## Reading the inventory

The 639 rows cover functions declared by GAUL's installed headers, including
platform substitutes. The header column is relative to include/gaul except
for gaul.h itself. Source names refer to src/ or util/. The last four
columns record **default** dynamic exports. A dash means no export in that
configuration. The Autotools column identifies the exporting library.
The inventory excludes macros, callback typedefs and private static functions.

| Status | Count | Contract |
|---|---:|---|
| public | 557 | Common API available in all five reference installations |
| mpi, slang | 7, 13 | Only declared and exported with the corresponding feature |
| mpi-backend, threads-backend, fork-backend | 6, 2, 2 | Symbols exist in default builds. Enable the matching backend before calling them |
| openmp-backend, slang-backend | 5, 1 | Initialization and registration symbols exist even with the feature disabled |
| platform | 24 | Platform or compiler substitutes, including functions that may instead be macros or supplied by libc |
| internal | 12 | Implementation helpers, including the functions behind memory and logging macros |
| obsolete | 10 | Historical declarations with no active definition in the checked builds |

The obsolete entries cover four genome comparisons, four list sorting
functions, `mem_chunk_check_all_bounds_mimic` and `memory_set_pnt_label`.
They remain declared for source compatibility. Avoid calling them.
The seven MPI population transport routines require HAVE_MPI without W32_CRIPPLED.
The S-Lang wrappers cover logging, timers and random numbers.
`ga_intrinsic_sladd` has a stub when S-Lang is disabled.

MSVC exports 588 names and MinGW-w64 exports 585. The latter uses compiler
or system alternatives for dief, plog and usleep. Linux CMake exports 589
names by default, with seven additional MPI and thirteen additional S-Lang
functions when enabled. The three default Autotools libraries export
349, 191 and 49 names respectively.
Use the same MPI compiler wrapper and launcher for both library and client,
as shown in [INSTALL](../INSTALL). On a system with multiple MPI installations,
automatic discovery can load both implementations into one process.

## Online and offline fitness history

Use one application-owned `ga_fitness_history` per ordered stream of objective
evaluations. Call `ga_fitness_history_reset` before the first evaluation and
whenever the environment or optimisation direction changes. This clears both
counts, both means and the best value. Read the fields only after reset.
The zero values of the three statistics have no meaning until `samples > 0`.

Record the raw objective value before converting a loss to GAUL fitness.
Each successful finite evaluation counts once, including ties and repeated
evaluations of the same entity. Reading a cached score adds no observation.
For valid values x[1] through x[n], online is their arithmetic mean.
Offline is the arithmetic mean of the n running records, including the
current observation in each prefix. Use the prefix minimum for
`GA_STATS_MINIMIZE` and the prefix maximum for `GA_STATS_MAXIMIZE`.

| Values in evaluation order | Online | Running minima | Offline (min) | Running maxima | Offline (max) |
| --- | ---: | --- | ---: | --- | ---: |
| 4, 2, 2, 6 | 3.5 | 4, 2, 2, 2 | 2.5 | 4, 4, 4, 6 | 4.5 |
| 6, 2, 2, 4 | 3.5 | 6, 2, 2, 2 | 3 | 6, 6, 6, 6 | 6 |

For example, initialise the following application data with
`run_data run = {0};`, check that
`ga_fitness_history_reset(&run.history, GA_STATS_MINIMIZE)` succeeds and
pass `&run` as population data. Here `loss` returns 1 for a valid result
and 0 for failure. Check `run.record_error` separately after the run.

```c
typedef struct {
    ga_fitness_history history;
    int record_error;
} run_data;

static boolean evaluate(population *pop, entity *item)
{
    run_data *run = ga_population_get_data(pop);
    double value = 0;
    int ok = loss(item, &value);
    if (!ga_fitness_history_record(&run->history, ok, value))
        run->record_error = 1;
    if (ok) item->fitness = -value;
    return ok;
}
```

Pass success 0 for failure, even if the caller stores a finite penalty
such as GA_MIN_FITNESS. Success 1 accepts any finite double. A failed
evaluation, NaN or infinity increments only `failures`, once per call.
Both functions return 1 on success, including recording a failure.
A null pointer, invalid direction, invalid success flag or overflow of
the affected counter returns 0 and leaves the history unchanged.

Updates use constant space and incremental double arithmetic subject to
rounding. GAUL never records automatically or saves this state with a
population. The functions neither call the evaluator nor draw random
numbers. For parallel runs, collect results and replay them in a defined
order such as submission order. Do not update the same history concurrently.
Separate offline averages cannot in general be merged.

## Population convergence

`ga_population_convergence(pop, rules, rule_count, &result)` measures
agreement at corresponding loci in the current population. It reads
`entity_iarray` in its existing order. It does not evaluate fitness,
sort, draw random numbers, stop evolution or keep state between calls.
Equal fitness alone says nothing about a genotype match.

Supply exactly one `ga_convergence_rule` per chromosome index. Zero unused
fields. A rule describes the same positions in every entity. Its length
must be positive and at most `pop->len_chromosomes`. Different chromosomes
may have different lengths and types. Only the declared positions count.
For custom storage, the caller must ensure that each pointer has the
specified representation and length. GAUL cannot infer buffer sizes from
`void *`. For variable lengths within a single index, first provide a
common representation with explicit missing-value semantics.

| Rule kind | Equality at locus k |
| --- | --- |
| GA_ALLELE_INTEGER, GA_ALLELE_BOOLEAN, GA_ALLELE_CHAR | Exact equality of the corresponding int, boolean or char values |
| GA_ALLELE_BIT | Equality of packed bits as read by ga_bit_get, ignoring padding |
| GA_ALLELE_DOUBLE | Exact equality or the tolerance rule below |
| GA_ALLELE_CUSTOM | Call equal(left, right, k, userdata) with the two chromosome bases |

For finite doubles, accept a difference up to and including
`max(abs_tol, rel_tol * max(abs(a), abs(b)))`. Both tolerances must be
finite, with `abs_tol >= 0` and `0 <= rel_tol <= 1`. Both default to zero
in a zero-initialised rule. Signed zeros match, equal infinities match,
and NaNs never match. Tolerance describes pairs and need not be transitive.

A custom comparator must be symmetric and deterministic. Return 1 for
equal, 0 for different, or -1 on error. Keep the population and random
streams unchanged. GAUL calls the comparator once per corresponding
locus in each pair, in increasing order of higher rank, lower rank,
chromosome and locus. The lower rank is the left argument. Measure
between updates to the population, with no concurrent writers.

Each of `result.genotypes`, `result.chromosomes` and `result.alleles`
contains 64-bit `matches` and `comparisons`, plus their ratio `fraction`.
For N entities, C chromosomes, L total loci per entity and P = N(N-1)/2
unordered pairs, the denominators are P, P*C and P*L respectively.
A chromosome matches if every locus matches. A genotype matches if
every chromosome matches. For example, comparing (00, A), (00, A)
and (01, A) gives 1/3 matching genotypes, 4/6 matching chromosomes
and 7/9 matching alleles.

The function returns 1 on success. With fewer than two entities the
counts are zero and fractions are NaN. Invalid rules, missing storage,
counter overflow and comparator errors return 0 without modifying the
output. Side effects in a user comparator cannot be rolled back.

### Optional stopping hook

For a single 32-bit chromosome, pass this function as the generation
hook to `ga_genesis_bitstring`. This example continues on measurement
error and stops only when all pairs match. Compare counts directly
to avoid rounding a nearly complete fraction to one.

```c
static boolean continue_search(int generation, population *pop)
{
    const ga_convergence_rule rule = {GA_ALLELE_BIT, 32, 0, 0, NULL, NULL};
    ga_convergence result;
    (void)generation;
    if (!ga_population_convergence(pop, &rule, 1, &result))
        return TRUE;
    return result.genotypes.comparisons == 0 ||
           result.genotypes.matches != result.genotypes.comparisons;
}
```

A complete scan costs P*L allele comparisons and constant auxiliary
space. With 32 loci, increasing N from 1,000 to 10,000 increases the
count from 15,984,000 to 1,599,840,000. For large populations consider
sampling the **generations** at which the hook runs. Every measurement
still covers all pairs. Run the installed consumer test executable
`convergence --timing` for five CPU time measurements per size using
one 32-locus integer chromosome. Timing is excluded from CI assertions.

## Steady-state replacement

Use `ga_evolution_steady_state` to update a ranked population one child
at a time. Pass a `GAreplace` callback to a `ga_genesis_*` constructor
or assign `pop->replace` before the run. The driver requires a callback.
The examples below use `GA_SCHEME_DARWIN` and assume finite scores for
all residents. They do not depend on adaptation callbacks.

| Operator | When to use it | Victim and acceptance | Ordering | Random draws |
| --- | --- | --- | --- | ---: |
| `ga_replace_by_fitness` | Preserve the best scalar scores | Accept a child at least as fit as the last resident and displace that resident | Descending numeric fitness, independent of the rank callback | 0 |
| `ga_replace_worst` | Admit weaker children while retaining the other residents | Always displace the last resident for an eligible child | `pop->rank` | 0 |
| `ga_replace_random` | Allow turnover at every rank, including the leader | Displace a randomly selected resident for an eligible child | `pop->rank` | 1 |

The new operators require finite fitness strictly above `GA_MIN_FITNESS`.
They discard NaNs and both infinities. The historical operator retains
its numeric tests (above the sentinel and at least the last score).
Return FALSE from the evaluator for invalid results, including nonfinite
values. The driver removes failures and scores at or below the sentinel
before replacement. With no resident, all three discard the pending child.
A discarded child consumes no replacement draw.

### Choosing an operator

For example, given ranked scores 9, 7, 3 and a child scoring 2,
fitness replacement leaves 9, 7, 3. Worst replacement yields 9, 7, 2.
Random replacement yields 7, 3, 2 if it selects rank zero. With a child
scoring 7, worst replacement keeps the original 7 ahead of the new one.
A single resident can be displaced even if it is the best ever seen.
Keep a separate copy of the best solution if that record must survive.

```c
/* Given a configured population with evaluation and variation callbacks. */
pop->replace = ga_replace_worst;
ga_evolution_steady_state(pop, 1000);
```

For minimisation, use a consistent custom ranker with the new operators.
A positive return means the first entity ranks higher. The following
example also makes the global stream reproducible for a fresh run.

```c
static int lower_cost(population *p, entity *a, population *q, entity *b)
{
    (void)p;
    (void)q;
    return (a->fitness < b->fitness) - (a->fitness > b->fitness);
}

static void search(population *pop)
{
    random_seed(87);
    pop->rank = lower_cost;
    pop->replace = ga_replace_random;
    ga_evolution_steady_state(pop, 1000);
}
```

The driver ranks the initial population. Each new operator inserts the
child just after the remaining ties and preserves resident order. Use a
consistent, side-effect-free ranker. The random operator calls the global
`random_int(pop->orig_size)` exactly once per accepted child, even for one
resident. This uses the existing modulo mapping. Other callbacks can draw
from the same stream and affect the selected rank.

### Callback and ownership contract

At the start of an iteration, `orig_size` records the resident count.
In `entity_iarray`, ranks below that boundary are residents. The suffix
contains pending children. The driver evaluates the crossover daughter,
then the son, then the mutation child. It offers surviving children to
replacement in **son, daughter, mutation child** order. Each call sees
the results of earlier calls. A newly admitted child can be displaced
in the same iteration. Pending siblings are never selected as victims.

A callback must consume exactly one pending child. On acceptance it
moves the child into the ranked prefix and releases the victim. On
rejection it releases the child. In both cases size decreases by one,
`orig_size` stays fixed and the other pending children retain their order.
Surviving entities keep their IDs. GAUL releases the removed entity's
data and chromosomes through the usual destructors. Do not retain a
pointer to a removed entity or release it again. A direct call requires
a ranked prefix and a child from that population's pending suffix.

In contrast, `ga_evolution` makes survival decisions for an entire
generation using the configured elitism policy. It never uses this
callback for that decision. Setting `GA_ELITISM_PARENTS_SURVIVE` does
not protect the best resident from random steady-state replacement.

### Saving a population

The POPULATION 004 format retains all earlier callback IDs, including
79 for fitness replacement. Worst and random replacement use IDs 117
and 118. Older readers cannot load these new IDs. The previous MSVC
build returns NULL and may log a null-pointer cleanup warning in this
case. For export to an older version, write a separate copy with a
supported replacement policy. Continuing under a different policy can
change the trajectory. Reinstall application callbacks such as
`lower_cost` and the evaluator after reading a file.
Save and restore the global random stream separately for replay.

## Owned list chromosomes

Use `ga_list_population_new(size, chromosomes, limit, &config)` for a
variable-length sequence of application values. A new population starts
empty with the requested stable size. Every new entity has one empty
doubly linked list per chromosome. The allowed length of each list is
0 through `limit`, inclusive. The constructor installs deep replication,
destruction, swap mutation and single-point crossover. Set evaluation,
selection and, if required, seeding before calling an evolution driver.

The [list_sequence example](../examples/list_sequence.c) evolves the word
`GAULGAUL` from 48 sequences of length 0 through 12. It scores matching
positions minus the absolute difference in length. The mutation callback
chooses insertion, deletion or a swap. The generation hook stops on an
exact match. Run `list_sequence` without arguments. The seed is 185388.

### Ownership

The application owns the `ga_list_config` and its `userdata`. Keep both
alive for every population and clone that uses them. GAUL stores the
configuration pointer in `pop->data`. Access application state through
`config->userdata`. Leave the population data hooks unset and keep the
configuration unchanged during use. Define the following functions using
the same allocator and value representation throughout.

* `copy(value, userdata)` returns a new independent non-null value. Copy
  nested allocations too. The caller retains the original input.
* `release(value, userdata)` disposes of one owned value exactly once.
  GAUL owns and frees the list nodes. An empty list has a null head.
* The optional codec functions below transfer values between memory
  and a file. They never receive ownership of the supplied buffer.

Read a chromosome through `DLList *head = item->chromosome[c];` in C.
Treat links and values as read-only views. Keep entities within populations
using the same configuration. Use the edit functions to invalidate cached
fitness and phenome data. Do not retain node pointers across edits.
In contrast, the historical `ga_chromosome_list_*` hooks own the nodes
and borrow the payloads. Their replicate hook replaces previous nodes
and retains payload pointers. Never mix the two ownership models.

### Editing and reproduction

Indices and cuts start at zero. The checked functions return 1 for
success and 0 for invalid indices, incompatible output aliases, length
violations or a failed copy. Failed edits leave the target lists unchanged.

| Function | Operation |
| --- | --- |
| `ga_list_insert` | Copy one value before the given position. Position length appends. |
| `ga_list_remove` | Delete a position and release its value. |
| `ga_list_swap` | Exchange two payloads. Equal valid indices are a no-op. |
| `ga_list_crossover` | Copy a maternal prefix and paternal suffix to the daughter, and the complementary parts to the son, for one chromosome. |

A cut counts values retained in the prefix. For example, cuts 2 and 1
on ABC and XY produce ABY and XC. Either cut may lie at an endpoint.
Parents may coincide. The two output entities must be distinct from
each other and the parents. Both results are built before either is
installed. Copying, crossover and destruction use iterative traversals.
Indexed edits take linear time. Repeated appends can take quadratic time.

The `ga_mutate_list_swap` callback copies the parent and selects one
chromosome. If it has at least two positions it swaps two distinct ones.
`ga_crossover_list_singlepoints` selects one cut per parent per chromosome
using the global generator. The second cut is restricted so both offspring
fit the limit. The legacy void replication, mutation and crossover hooks
cannot return an error. A copy failure in these hooks invokes GAUL's fatal
error handler. Use checked edits for recoverable application failures.
For parallel use, application callbacks and their state must be thread-safe.

### List files, version 1

Use a nonzero application-specific `schema`, a positive `max_bytes` per
value and both codec callbacks. Change the schema when the encoding changes.
`encode(value, NULL, 0, userdata)` returns the required byte count, then
`encode` fills a buffer of exactly that capacity and returns the same
count. Zero means failure. `decode(buffer, length, userdata)` must check
the input and return an independently owned value or NULL on failure.
Do not write pointers or compiler-dependent object layouts.

```c
/* source and restored use the same schema, chromosome count and limit. */
if (!ga_list_population_write(source, "sequences.dat")) return 0;
if (!ga_list_population_read(restored, "sequences.dat")) return 0;
```

Population reads require an empty, already configured destination.
`ga_list_entity_write` and `ga_list_entity_read` transfer a single
entity. A successful entity read appends it and returns its pointer.
Other file operations return 1 on success. A failed read returns NULL
or 0 and removes any partially loaded entities. Encoding completes before
the destination is opened. Use a fresh file for a checkpoint since disk
write failure can leave an incomplete file. Files are buffered in memory
and limited to LONG_MAX bytes.

All integers are unsigned 32-bit little endian. The header consists of
the four ASCII bytes LIST followed by version 1, kind (1 for an entity,
2 for a population), schema, chromosome count, length limit and entity
count. Each entity in rank order starts with its scalar fitness as an
eight-byte little-endian IEEE 754 binary64 value. Each chromosome has a
node count and then a byte count and encoded bytes per node. Extra or
incomplete records, zero-length values and incompatible headers fail.

The file preserves sequences and scalar fitness. The caller supplies
callbacks, settings and stable size. IDs, cached application data, PRNG
state and generation counters are outside the format. Vector fitness
is unsupported. Use the dedicated list functions. The fixed-size formats
POPULATION 004 and ENTITY 001 and MPI chromosome transport do not support
these variable-length records.

## Ordered binary tree chromosomes

Use `ga_tree_population_new(size, chromosomes, &cfg)`. Supply one
`ga_tree_limit` per chromosome in `cfg.limits`. Each maximum node count
must be positive. Depth starts at zero at the root, so a depth limit of
zero allows a single leaf. Both limits are inclusive. The population's
`len_chromosomes` holds the largest node limit. The actual size of each
tree comes from `ga_tree_nodes`.

The application owns the configuration, limits and user data. Keep them
alive and the configuration and limits unchanged for all clones. GAUL
borrows `&cfg` in `pop->data`. Leave population data hooks unset.
`cfg.values` reuses the list value callbacks described above. Copy and
decode must each return a fresh, independently owned non-null value on
success. Release must accept either kind of result. Two input nodes may
borrow the same value. GAUL copies each separately. A failure during
mandatory entity replication is fatal.

### Building and inspecting a tree

An entity starts with uninitialized slots. Initialize every chromosome
before evaluation, mutation, crossover or saving. For example, given a
population whose value callbacks handle strings, this builds a subtraction
with its right child listed before its left child in the input array.

```c
ga_tree_node input[] = {{"-", 2, 1}, {"1", -1, -1}, {"x", -1, -1}};
if (!ga_tree_set(pop, item, 0, input, 3)) return 0;
```

Index 0 is the root. A missing child has index -1. Left and right are
distinct even for a unary node. GAUL rejects null values, empty arrays,
invalid indices, cycles, shared nodes, unreachable nodes and limit
violations. Validation, copying and destruction use no recursion.
`ga_tree_nodes(pop, item, c, &count)` lends a read-only array in root,
left, right preorder. Here the order is `- x 1`. Null with count zero
indicates an invalid request or an uninitialized slot. Pass NULL for an
unneeded count. Discard views and indices when the chromosome changes
or the entity is released. Use only entities belonging to the population.

### Variation and initialization

* `cfg.generate(c, max_nodes, max_depth, &count, cfg.values.userdata)`
  lends a subtree with root at index zero until GAUL copies it. Use
  persistent scratch space, private to each concurrent call. The depth
  budget is relative to that subtree's root.
* `ga_seed_tree` stages all chromosomes and returns FALSE on failure.
  Call it directly to handle generator failures. Automatic population
  filling requires a generator that always succeeds. The installed seed
  hook stops on failure because the fill loop ignores return values.
  Without a generator, initialize manually and supply your own mutation
  or disable it.
* `ga_mutate_tree_subtree` selects one chromosome and one node uniformly,
  then requests a replacement within the remaining budgets. A missing
  or rejected proposal leaves a deep copy of the parent.
* `ga_tree_crossover` exchanges two specified preorder subtrees in one
  chromosome. Both outputs must be distinct from each other and the
  parents. Other chromosomes are untouched. The installed callback
  `ga_crossover_tree_subtrees` tries one random pair per chromosome
  and copies both parental chromosomes if that exchange fails.

Checked edits leave their destinations unchanged on failure. Successful
edits invalidate cached evaluation data. Applications enforce any
value-specific arity or type rules. The [tree_expression example](../examples/tree_expression.c)
uses binary arithmetic and leaves `x` and `1`. Run it without arguments
to fit `x*x+x` on integers from -3 to 3 with 48 individuals and seed
185389. Output uses prefix notation. A zero error describes the samples.

### TREE 1

Use `ga_tree_entity_write` and `ga_tree_entity_read` to append a saved
individual to a configured population. Use `ga_tree_population_write`
and `ga_tree_population_read` to restore rank order into an empty
population. Reading requires the same schema and limits. A failed read
removes all newly appended individuals. Encoding finishes before opening
the destination. Use a separate file to protect against write errors.
As with LIST 1, use scalar fitness and a nonzero schema and byte limit.
Callbacks, runtime state and random streams are external to this format.
Use the dedicated readers and writers. POPULATION 004, ENTITY 001 and
LIST 1 cannot represent these chromosomes.

All words are unsigned 32-bit little endian. The header starts with
ASCII `TREE`, version 1, kind (1 entity, 2 population), schema,
chromosome count, largest node limit and entity count. Each chromosome
then contributes its node and depth limits. Each entity begins with
little-endian binary64 fitness. For each chromosome write its node count
and preorder nodes. Each node stores left and right indices (0xffffffff
for absent), encoded byte count and that many bytes. Trailing bytes are
invalid. Files are buffered in memory and limited to LONG_MAX bytes.

## Reproducing the checks

The installed consumer project compiles each of 30 API and compatibility
headers twice in a single C translation unit and again in C++. It also
compiles aggregate orders in both languages and links C++ references from
the inventory through the umbrella and both header orders. The C consumer
calls all nine MT19937 functions. C and C++ clients also run the
[ACO solver](aco-api.md) and use the [PSO API](pso-api.md).
Run `ci/verify.py` as described in INSTALL.

For the 0.1853 development headers, add `--tree-chromosome` to the
`check.py --reference` comparison below. It requires 34 additional exports
and checks declarations and layouts against `local-*.txt`,
`restart-declarations.txt`, `history-*.txt`, `convergence-*.txt`,
`replacement-declarations.txt`, `list-declarations.txt` and
`tree-declarations.txt` in `tests/baseline`.
Use `--list-chromosome` for step 8.8, `--replacement` for step 8.7, `--convergence`
for step 8.6.2, `--fitness-history` for step 8.6.1,
`--full-restarts` for steps 8.3 through 8.5 or `--local-search` for 8.2.
The commands as printed check the historical 0.1852 candidate.

For the binary comparison, follow the [baseline setup](https://github.com/aqpanaciy/gaul-devel/blob/master/docs/baseline-0.1851.md).
Use the current probe scripts with the same extracted 0.1851-0 source tree
for both captures. Set OLD and NEW to the installed reference and candidate
prefixes. D must be a fresh scratch directory. For Linux CMake run the following commands.

```sh
python3 -B tests/baseline/capture.py --source "$SRC" --prefix "$OLD" --out "$D/old"
python3 -B tests/baseline/capture.py --source "$SRC" --prefix "$NEW" --out "$D/new"
python3 -B tests/baseline/check.py cmake "$D/old"
python3 -B tests/baseline/check.py cmake "$D/new" --reference "$D/old"
python3 -B tests/baseline/replay.py "$D/old/build" "$OLD" "$NEW" "$D/replay" --release-1852
```

For Autotools pass `--autotools` to both captures and use target `autotools`.
For Windows use `msvc-x86`, `msvc-x64` or `mingw-x64` and the corresponding
capture flags. Use the separate MinGW reference from the baseline report.

The strict baseline remains unchanged. The optional comparison authenticates
the reference files against their recorded hashes, then compares declarations
and layout entries with multiplicity independent of order. It accounts for
the MPI guard, the removal of the DLL attribute from the MSVC log_func
typedef since the tag, and the addition of ga_search.h to Autotools.
The historical Autotools installation of gaul_config_win.h is retained.
The comparison requires exactly eight additional exports, two for ACO and
six for PSO. The reviewed declarations and offsets are recorded in
`tests/baseline/aco-*.txt` and `tests/baseline/pso-*.txt`. The existing symbols, signatures, layouts
and trajectory hashes outside these changes must match.

Use `--release-1852` only for 0.1851-0 headers and a 0.1852-0 replacement.
The original C smoke client requires exact version equality. After checking
both generators it prints the header version and returns 1 on this upgrade.
Replay requires that exact output and exit status, independently checks
both version numbers and exercises the Gray code round trip skipped by
the client's short-circuit test. It also compares both old OneMax binaries
against the verified traces. Without this option both C runs must succeed.

Replay copies the original executables into a new directory. It writes
POPULATION 004, ENTITY 001, native random_state and portable MT19937
snapshots with the old library and reads them with both installations
without recompiling. Native records are only tested within one ABI.
