# Standalone local search versus PSO, GA and DE

PSO Classic reached absolute error at most 1e-6 in 1080 of the 1600
task, dimension and seed combinations. Hill Climbing was particularly
useful on Sphere and Rosenbrock. Simplex solved all 100 five-dimensional
Rosenbrock trials with ten starts. Neither local solver was competitive
on Ackley. Keep both local methods available for explicit selection in
the hybrid interface. Preserve the option to spend a long uninterrupted
budget on one trajectory.

## Results

Each cell below counts hits across four dimensions and 100 seeds per
dimension. Totals give every cell equal weight. They describe this
matrix and these parameters only. The [full table](benchmark/0.1853/local/output/report.md)
separates dimensions. The [summary](benchmark/0.1853/local/output/summary.csv)
includes all three error targets.

| Method | Sphere | Rosenbrock | Rastrigin | Ackley | Total / 1600 |
| --- | ---: | ---: | ---: | ---: | ---: |
| PSO Classic | 400 | 100 | 182 | 398 | 1080 |
| GA | 400 | 0 | 140 | 400 | 940 |
| DE rand/1/bin | 300 | 200 | 197 | 200 | 897 |
| Hill, one start | 400 | 228 | 5 | 1 | 634 |
| Simplex, ten starts | 300 | 203 | 33 | 13 | 549 |
| Hill, ten starts | 400 | 94 | 29 | 9 | 532 |
| Simplex, one start | 294 | 182 | 7 | 2 | 485 |

- **Sphere.** At 20D both Hill schedules and PSO hit the target in all
  trials. Hill took a median 1037 evaluations to first hit, PSO 18430
  and GA 14026.5. Simplex reached the target once with one start and
  never with ten. Its median errors were 2.515 and 4.397 respectively.
- **Rosenbrock.** At 5D DE and ten-start Simplex scored 100/100, while
  PSO scored 0/100. At 10D a single Hill run reached 48/100 and a single
  Simplex run 23/100 versus 0 and 3 with ten starts. At 20D only
  single-start Hill reached the target (8/100, Wilson 95% interval
  4.1% to 15.0%). It had a median error of 0.0702 versus 0.0624 for
  ten starts and 10.09 for PSO. Ranking by hits can differ from ranking
  by median error.
- **Rastrigin.** At 5D fixed DE reached 97/100 and PSO 82/100.
  Only GA recorded hits at 10D and 20D (12 and 1). Additional local
  starts helped at 2D but did not solve the larger instances.
- **Ackley.** At 20D GA reached 100/100 and PSO 98/100. Neither local
  configuration reached the strict target at 10D or 20D.

## Protocol and limits

Use the [accepted Research data](benchmark-acceptance-0.1853.md) for all
4800 GA, corrected DE (F=0.8, CR=0.9) and PSO Classic trials. The 6400
new local trials use the same tasks, sizes 2, 5, 10 and 20, and seeds
185400 through 185499. Every trial ended at the 100000-call budget,
including all initial evaluations. No result from the earlier
[PSO hybrid study](pso-local.md) enters these estimates.

The [worker](../benchmarks/continuous/local.c) regenerates the 100
uniform points in v1 evaluation order using the built-in generator.
The report checks the pool SHA-256 against all three controls. Neither
local solver sees scores for the unused points. The primary schedule
launches ten fresh searches of 10000 calls from the first ten points
in order. Only the reported best and first-hit counters carry across
starts, with one continuous random stream per trial. A follow-up
sensitivity check runs 100000 calls from the first point alone. There
is no swarm update or exchange of solutions between local starts.
The initial **evaluated** sets differ from the population algorithms.
No v1 paired test is applied. These are exploratory quality results
on reused seeds. No elapsed-time comparison was made.

- Simplex uses ga_simplex_double with initial step 0.1. GAUL controls
  its internal restarts. Every vertex and repeat evaluation counts.
  The adapter rejects trailing requests within an unfinished iteration
  with worst fitness before invoking the objective. Across 1600 trials
  per schedule, 73182 requests were suppressed with ten starts and
  8516 with one. Only evaluated points enter the result.
- Hill uses ga_next_ascent_hillclimbing with the mutation rule from
  the hybrid study. Each axis starts positive at 0.1. A strict gain
  multiplies its step by 1.2. Failure reverses direction and two
  consecutive failures on that axis halve the step. Bounds are
  [1e-10, 1]. Each new start resets the per-axis state.
- Both callbacks clip coordinates to the registered domain, minimise
  raw cost via negative fitness and charge the initial point. A
  truncated run returns the best observed prefix. A new process starts
  over. This study does not implement suspension and continuation.

The [runs](benchmark/0.1853/local/output/runs.csv) record status, error,
calls and first hits. Zero means no hit. A block-local first hit is
offset by all preceding calls. Use one trial per seed for Wilson 95%
intervals. The median error interval uses order statistics 40 and 61
of 100 (conservative two-sided 95% coverage under independent samples).
ERT sums first-hit calls and the full cost of misses, divided by hits.
Empty ERT means no hits. Each block archive records its starting point,
best point, objective, counters and source pool hash. The reader checks
the scores independently with the existing portability tolerances.

## Reproduction and checks

The library source was e75be2c1d2d5af49b78a341c029ecb5c79bdcf7e plus
the benchmark additions in this change. The earlier controls identify
their original source separately. The new runs used GCC 15.2.0 Release
(-O3 -DNDEBUG), WSL2 x86-64, Python 3.14.4 and eight independent
processes. Use the [build instructions](../benchmarks/README.md) with
Ninja and a fresh output directory. The first command below replays the
published evidence without a compiler.

```sh
python3 -B benchmarks/continuous/local_report.py docs/benchmark/0.1853/local build/replay
worker=build/bench/benchmarks/benchmark_local
python3 -B benchmarks/continuous/local_series.py "$worker" build/local/multi --jobs 8
python3 -B benchmarks/continuous/local_series.py "$worker" build/local/single --jobs 8 --single
python3 -B benchmarks/continuous/local_report.py build/local build/local/output --check-worker build/bench/benchmarks/gaul_benchmark
```

The optional last flag repeats the 48 population controls at seed 185400
on the original toolchain. Initial hashes, configuration, calls, status,
errors and first hits matched. Linux and Windows produced byte-identical
report, summary and run files from the same raw data. The CTest
`benchmark_local` checks per-call scores, exact prefixes including zero,
initialisation, the restart boundary and invalid arguments. It passed
on GCC, Clang with ASan and UBSan, MSVC x86 and x64 and MinGW-w64 x64.

For an independent objective counter on GNU/Linux, link the same worker
objects with the following probe. Repeat both series commands with this
binary and fresh destinations. Compare the uncompressed blocks.csv files.
The probe aborts unless exactly 100000 calls reach real_value in a process.
Both repeat series matched all 35200 block records byte for byte.

```sh
b=build/bench
obj=$b/benchmarks/CMakeFiles/benchmark_local.dir/continuous
gcc -O3 -DNDEBUG "$obj/local.c.o" "$obj/tasks.c.o" benchmarks/continuous/local_audit.c \
  -Wl,--wrap=real_value -L"$b" -Wl,-rpath,"$PWD/$b" -lgaul -lm -o "$b/local_audit"
```
