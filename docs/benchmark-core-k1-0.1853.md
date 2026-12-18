# K1 · Sequential evolution scaling on GAUL 0.1853 development sources

At 5000 to 20000 individuals, doubling the population multiplied the
three-generation median by 3.90–3.95. Each doubling only doubles the
number of fitness calls. In this range the measured cost is close to
quadratic. Inspect retirement and ID lookup before optimising sorting.

![Three-generation scaling on logarithmic axes](benchmark/0.1853/core/k1/scaling.svg)

[All timings and phase shares](benchmark/0.1853/core/k1/report.md)
· [Methods and commands](../benchmarks/core/README.md)
· [Checksums](benchmark/0.1853/core/k1/SHA256SUMS)

## Conditions

The library was built from `1efbec9b45a80042e7da39cf341a7f2719eb4256`.
The private K1 driver accompanies these data. Both sequential Release
series ran on the same Xeon X5675 host, GCC 15.2 under WSL2 and MSVC
19.52 x64 on Windows. The series overlapped and used the OS scheduler.
The run measures scaling within each environment. Small differences
between platforms or releases cannot establish a speed advantage.

OneMax used 64 bits, the built-in generator, tournament selection,
double-point crossover (0.9), single-point mutation (0.1) and PARENTS_DIE.
Each row through 20000 uses the median of three fresh processes seeded
with 12345678, 12450407 and 12555136. For 100 individuals GCC varied
from 1.28 to 2.55 ms. Treat that point as a functional check.

| Population | Calls in three generations | GCC ms | MSVC ms |
| ---: | ---: | ---: | ---: |
| 100 | 670 | 2.53 | 1.21 |
| 1000 | 6700 | 37.87 | 35.89 |
| 5000 | 33500 | 649.29 | 725.76 |
| 10000 | 67000 | 2533.64 | 2839.27 |
| 20000 | 134000 | 9940.80 | 11211.69 |
| 50000 | 335000 | 63222.41 | 70253.20 |
| 100000 | incomplete | timeout | timeout |

At 50000 and 100000 each first attempt crossed the 60 s cap. The
corresponding instrumented runs were skipped. The 50000 row uses
a separate clean process per host with a 150 s cap and seed 12345678.
The phase builds also repeated that point. All large processes had
a 1 GiB memory limit. The initial timeouts remain in runs.csv.
No completed measurement or extrapolation is reported at 100000.

For 30 generations and seed 12345678 the full cycle took 249.61 ms
on GCC and 287.68 ms on MSVC at 1000. At 10000 it took 20.23 s and
24.40 s respectively. Both hosts reached 64 bits and completed all
580000 calls at 10000. Longer runs amortise initialisation and extinction.

## Where the time goes

At 10000 and three generations, survival accounted for 83.21% on GCC
and 54.05% on MSVC. Extinction took another 12.81% and 5.57%.
Initial and offspring evaluations together took under 0.8% on either
build. At 30 generations survival reached 94.26% and 59.33%.
The measured survival interval includes ranking and trimming. K2 will
separate them and compare policies. These shares apply to a cheap
objective and cannot predict performance for expensive evaluations.

Crossover including parent choice and allocation took 2.29% on GCC
and 37.09% on MSVC at 10000. The [logging macro](../util/gaul/log_util.h)
checks verbosity before evaluating arguments on GCC. MSVC calls a
function. The [mating loop](../src/ga_optim.c) supplies ID and rank
lookups even when verbose output is disabled. MSVC recorded 57000
extra ID searches, matching the number of parents selected across
crossover and mutation. K3 can isolate logging costs directly.

At 10000 the [GCC counters](benchmark/0.1853/core/k1/gcc/counters.csv)
show 3031494960 inspected ID slots and the
[MSVC counters](benchmark/0.1853/core/k1/msvc/counters.csv) show
4435036456. Both record 67000 removals and 570 million pointer shifts.
Each generation retires N parents in reverse rank order. Each removal
shifts the same 1.9N offspring. The resulting 5.7N² assignments over
three generations represent 4.56 GB of logical pointer copies at 10000.
This quantity is independent of physical memory traffic.

A separate Callgrind 3.26.0 run on the unmodified GCC library at
2000, three generations and seed 12345678 attributed 606993640 of
733582249 instructions (82.74%) directly to `ga_get_entity_id`.
The previous e6358f3 study counted exactly the same number in that
function. The ratio describes instructions. Native timing comes
from the clean builds alone.

```sh
valgrind --tool=callgrind --callgrind-out-file=k1.cg build/k1/clean/evolution 2000 3 12345678
callgrind_annotate --inclusive=no --threshold=95 k1.cg
```

## Validation and uncertainty

The completed trials agree on final best genomes, scores
and evaluation counts across modes and platforms for completed matching
cases. All 16 paired generation snapshots through 10000 matched on
ordered genome and fitness fingerprints and generator state. The local
e6358f3 archive `GAUL-evolution-profile.zip` supplied 14 common clean
runs per platform. All 28 final best genomes and scores matched.
This comparison does not establish identity of unrecorded events.

The quick matrix and four validation tests passed on both hosts.
Valgrind Memcheck on the four GCC modes at 100 individuals, three
generations and seed 12345678 found no errors or unreleased blocks.
These diagnostic runs are excluded from the timing data.

At 10000 the median instrumented total differed from the clean median
by −0.26% on GCC and +0.07% on MSVC. Within a timed run the unassigned
remainder was about 0.0002% on either host. These quantify different
effects. The remainder includes loop and timer overhead. Independent
processes also vary with cache state, scheduling and instrumentation.
The counter build took 1.16× and 1.68× the corresponding first-seed
clean time. Keep that build out of speed comparisons.

For 0.1855 test constant-time slot access and bulk parent retirement
independently, then together. Require unchanged survivor order,
ID reuse and RNG trajectories before interpreting any speedup.
