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

The 614 rows cover functions declared by GAUL's installed headers, including
platform substitutes. The header column is relative to include/gaul except
for gaul.h itself. Source names refer to src/ or util/. The last four
columns record **default** dynamic exports. A dash means no export in that
configuration. The Autotools column identifies the exporting library.
The inventory excludes macros, callback typedefs and private static functions.

| Status | Count | Contract |
|---|---:|---|
| public | 532 | Common API available in all five reference installations |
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

MSVC exports 563 names and MinGW-w64 exports 560. The latter uses compiler
or system alternatives for dief, plog and usleep. Linux CMake exports 564
names by default, with seven additional MPI and thirteen additional S-Lang
functions when enabled. The three default Autotools libraries export
324, 191 and 49 names respectively.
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

## Reproducing the checks

The installed consumer project compiles each of 30 API and compatibility
headers twice in a single C translation unit and again in C++. It also
compiles aggregate orders in both languages and links C++ references from
the inventory through the umbrella and both header orders. The C consumer
calls all nine MT19937 functions. C and C++ clients also run the
[ACO solver](aco-api.md) and use the [PSO API](pso-api.md).
Run `ci/verify.py` as described in INSTALL.

For the 0.1853 development headers, add `--fitness-history` to the
`check.py --reference` comparison below. It requires nine additional exports
and checks declarations and layouts against `local-*.txt`,
`restart-declarations.txt` and `history-*.txt` in `tests/baseline`.
Use `--full-restarts` for steps 8.3 through 8.5 or `--local-search` for 8.2.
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
