# Elite and Jump in the public PSO API

Jump reached error at most 1e-6 in all 48 Schwefel runs. None of the
other policies reached it. On Shifted Rotated Rastrigin no run reached
the target. Elite had the lowest median error for both dimensions and
generators on that function. Keep restarts opt-in.

## Paired design

The [driver](../tests/pso/full_restarts.c) uses the [public API](pso-api.md)
with Selected, 20 particles, Clamp and no local search. The earlier
[restart study](pso-restarts.md) used PSO with Hill Climbing. Here each
policy gets exactly 500,000 objective calls, including all probes and
elite evaluations. Early stopping is disabled. Costs below are evaluation
shares, not timings. The 384 runs used GCC 15.2 Release on Linux x86-64.

Pair policies by function, dimension, generator and seed (185301 through
185312, separate from the earlier 152 through 163). The driver checks
that None, Elite and Jump have identical best scores at 10,000 calls.
Partial can intervene earlier. Elite and Jump check a 10,000-call window
and relative gain of 1e-6. Jump spends up to 2,000 calls per restart
on coordinate trials. Ten runs stopped partway through a probe series.
All scores are minimised on [-5,5] per axis. The functions follow study.c.

* Schwefel scales coordinates by 100. Its optimum is near 4.20968746
  on every axis. The implementation floors negative roundoff at zero.
* Shifted Rotated Rastrigin subtracts alternating +1.25 and -1.25,
  reflects across the plane normal to the all-ones vector, then flips
  the first axis. Seeds vary the optimiser, not this fixed rotation.

## Median final error

Each row has 12 paired seeds. W/L/T compares Jump against Elite with
absolute differences up to 1e-10 counted as ties. Cost is the percentage
of the Jump budget spent on coordinate trials.

| Function | D | Stream | None | Partial | Elite | Jump | W/L/T | Accepted / probes | Cost |
|---|---:|---|---:|---:|---:|---:|---|---:|---:|
| Schwefel | 20 | Built-in | 2329.4 | 888.29 | 1065.9 | 0 | 12/0/0 | 434 / 939140 | 15.65% |
| Schwefel | 20 | MT19937 | 2264.8 | 947.51 | 1125.2 | 0 | 12/0/0 | 416 / 945720 | 15.76% |
| Schwefel | 40 | Built-in | 6001.9 | 2123.5 | 2134.9 | 0 | 12/0/0 | 874 / 704000 | 11.73% |
| Schwefel | 40 | MT19937 | 5332.3 | 2374.8 | 2494.0 | 0 | 12/0/0 | 786 / 701920 | 11.70% |
| Shifted | 20 | Built-in | 35.321 | 19.402 | 10.447 | 11.442 | 2/9/1 | 0 / 789740 | 13.16% |
| Shifted | 20 | MT19937 | 34.825 | 15.919 | 10.945 | 12.934 | 4/8/0 | 0 / 785160 | 13.09% |
| Shifted | 40 | Built-in | 114.34 | 77.607 | 68.652 | 70.642 | 5/7/0 | 18 / 708000 | 11.80% |
| Shifted | 40 | MT19937 | 109.14 | 82.581 | 60.288 | 70.238 | 5/7/0 | 4 / 722240 | 12.04% |

On Schwefel, 2,510 of 3,290,780 probes improved the record (0.0763%).
Jump spent 13.71% of its budget on them. On the coupled function,
22 of 3,005,140 probes succeeded (0.00073%), all in 40D, at a cost of
12.52%. Jump won 16 pairs, lost 31 and tied once. Probes also advance
the stream and reduce the budget for subsequent sweeps. Paired outcomes
therefore measure the whole policy. Test additional rotations before
generalising these findings.

## Reproduce

From the repository root with a fresh build directory on Linux, run

```sh
set -e
b="$PWD/build/restart-study"
cmake -S . -B "$b" -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build "$b"
cmake --install "$b" --prefix "$b/prefix"
gcc -O3 -I"$b/prefix/include" -L"$b/prefix/lib" -Wl,-rpath,"$b/prefix/lib" \
    tests/pso/full_restarts.c -lgaul -lm -o "$b/compare"
head -1 docs/pso/full-restarts.csv > "$b/runs.csv"
for seed in $(seq 185301 185312); do "$b/compare" "$seed" >> "$b/runs.csv"; done
python3 -B tests/pso/full_restart_report.py "$b/runs.csv"
python3 -B tests/pso/full_restart_report.py docs/pso/full-restarts.csv
```

The [raw records](pso/full-restarts.csv) include actual restart and
replacement counts. The report validates the paired design and costs
for this specific swarm size, probe count and budget.
