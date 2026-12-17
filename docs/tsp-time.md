# TSP search under equal wall-clock budgets

ACO retained its advantage at 5 and 20 ms. At 1 ms the GA initialized
with randomized nearest-neighbour tours had a slightly lower mean gap.
This short-budget difference is descriptive. It does not establish a
general crossover time.

## Results

GCC 15.2 Release (-O3, NDEBUG), Ubuntu 26.04 under WSL2, Intel Xeon X5675,
logical CPU 2. Other builds were deferred until sampling finished.
The host was shared and the CPU was pinned but not reserved.

| Method | Mean gap at 1 ms | 5 ms | 20 ms | Exact hits at 20 ms out of 1,080 |
| --- | ---: | ---: | ---: | ---: |
| ACO | 39.46% | 10.52% | 5.59% | 509 |
| GA, random start | 119.21% (990 feasible) | 65.98% | 26.28% | 297 |
| GA, greedy start | 39.08% | 22.11% | 14.66% | 334 |
| Randomized nearest neighbour | 40.69% | 30.37% | 24.90% | 409 |

At 1 ms the randomly initialized GA missed all 90 sparse 64-vertex
cases. All other cells have 1,080 feasible results. On the 64-vertex
metric graphs the greedy-start GA led ACO at 1 ms (41.54% versus
112.79%). By 20 ms their mean gaps were 9.21% and 8.92%, respectively.

| Vertices | ACO at 20 ms | GA | GA with greedy start | Nearest neighbour |
| ---: | ---: | ---: | ---: | ---: |
| 10 | 0.13% | 1.14% | 0.60% | 0.005% |
| 16 | 0.42% | 7.61% | 4.59% | 2.14% |
| 32 | 3.77% | 24.16% | 17.04% | 24.30% |
| 64 | 18.04% | 72.23% | 36.41% | 73.17% |

At 20 ms ACO had a lower mean cost than the random GA on 33 of 36
graphs (two ties, one loss). Against the greedy-start GA the counts
were 28 wins, six ties and two losses. At 64 vertices the random GA
completed a median 18,048 attempts compared with 940.5 for ACO. No
method reached an exact optimum at this size. On ten vertices the
nearest-neighbour baseline reached the optimum in 269 of 270 trials.

Across the three separate passes, mean gaps at 20 ms ranged from
5.590% to 5.599% for ACO, 14.647% to 14.657% for the greedy-start GA
and 26.281% to 26.323% for the random GA. The next comparison should
vary the crossover while keeping the initialization, mutation,
budgets and validation unchanged. The results apply to the current
OX implementation and these instances.

## What changed

The [fixed-budget study](tsp-comparison.md) gave each algorithm 2,048
attempts. Here each algorithm has the same elapsed time to produce a
feasible cycle. The 36 matrices, reference optima, methods, operators,
parameters and MT19937 seeds 0 through 29 are unchanged. Each trial
starts from scratch. Snapshots at 1, 5 and 20 ms follow the same search.

## Measurement protocol

The sequential C runner uses CLOCK_MONOTONIC on Linux and
QueryPerformanceCounter on Windows. The clock starts before stream
creation, population initialization or trail setup. It includes the
cost of constructing and checking each candidate. Input parsing,
reference solutions, report generation and independent route validation
are outside the budget. The clock is read for every attempted evaluation,
including dead ends, with the same rule for all four methods.

Only attempts completed by the deadline count. An evaluation finishing
exactly on the boundary is included. When the next evaluation crosses a
deadline, the runner saves the previous incumbent and counters before
considering the new value. Multiple deadlines can pass in a single pause.
The GA finishes its current generation for safe cleanup. Late candidates
cannot change a snapshot. These are quality-at-time measurements, not
guarantees that the caller regains control within 20 ms. Median return
overhead beyond 20 ms was 2.4 µs for ACO and 25.7 µs for the random GA.

For each graph and repetition, seed 30 warms up all four methods and
is discarded. The starting method rotates with seed and repetition.
Three passes give 12,960 measured runs and 38,880 snapshots. At each
deadline select the repetition with the median number of attempts for
each graph, seed and method, breaking ties by repetition index. This
avoids choosing a run by its quality. The 1,080 selected results per
method at each deadline represent 36 graphs, with 30 seeds per graph.

Mean gap is 100 × (tour length / optimum − 1), averaged only over
feasible results. Missing tours have cost −1 in the raw data. Exact
hits use all trials as the denominator. Paired comparisons report
missing pairs separately. Graph-level comparisons require feasible
results for all 30 seeds of both methods. Instance counts are small
and complete and sparse graphs share weights. Seeds and repetitions
do not increase the number of independent graphs.

## Reproduce

Follow the [standalone CMake build](aco.md#reproduce). The command below
uses Linux CPU affinity. Replace CPU 2 with an available logical CPU.
Run on an otherwise idle machine. Use fresh output filenames.

```sh
taskset -c 2 python3 -B tests/aco/timed.py build/aco/aco_study --report build/aco/time.csv.gz
python3 -B tests/aco/time_report.py build/aco/time.csv.gz --summary build/aco/summary.csv
python3 -B tests/aco/time_report.py docs/tsp-time.csv.gz
```

The [raw gzip CSV](tsp-time.csv.gz) records every repetition. The
[summary CSV](tsp-time-summary.csv) groups by deadline, family and
dimension. Family `all` pools the families and dimension 0 pools all
sizes. The raw `last_us` is the timestamp of the last accepted attempt
relative to the start, or zero without an attempt. The `elapsed_us`
field includes cleanup for the whole 20 ms run and repeats on all
three rows. A tour lists the vertices in order with the return implied.

The runner checks coverage, deadlines, tour costs, missing edges,
feasibility and monotonicity. The report also checks consistency with
the recorded 128, 512 and 2,048 evaluation checkpoints and the first
best index in the previous study. It requires the same cost for equal
attempt counts. Time cutoffs may produce different counts on a replay.
The deterministic C contract test exercises exact boundaries, skipped
deadlines and late results. The timed smoke test uses only seed zero
on the first sparse graphs of size 10 and 64.
