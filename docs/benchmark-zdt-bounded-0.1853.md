# Bounded Pareto survival and NSGA-II on ZDT1–3

## Design

Step 6.5.1 extends the [ZDT pilot](benchmark-zdt-0.1853.md). The question
is whether 100 parents can preserve coverage through 100000 evaluations.
The [original controls](benchmark/0.1853/zdt/) and GAUL API stay unchanged.
The experimental policies run in a private generation hook. After the
initial population is scored the hook sets GAUL's temporary survival
capacity to the full union size. GAUL ranks the entire evaluated union.
At the next hook we select exactly 100 before recording survivors or
drawing parents. The internal capacity is checked on every complete
batch. Partial generations contribute to the evaluated archive only.

| CLI survival | Environmental selection | Parent tournament | Offspring |
| --- | --- | --- | ---: |
| best_set | GAUL objective winners and scalar fill | scalar | 190 |
| pareto_set | GAUL first front with scalar fill | scalar | varies with population |
| maximin | first front, farthest-first truncation, scalar fill | scalar | 190 |
| fronts | successive fronts and crowding | scalar | 190 |
| nsga2_190 | successive fronts and crowding | rank then crowding | 190 |
| nsga2 | successive fronts and crowding | rank then crowding | 100 |

Maximin retains the whole first front when it fits and fills remaining
slots by negative sum. On overflow, start with minimum f1. Repeatedly
maximize distance to the nearest retained point in objective space
scaled by each front range. The second choice is the opposite extreme
when distinct. A zero range contributes zero. Ties follow lexicographic
front order. A duplicate cannot displace a distinct location while
positive distances remain.

The [NSGA-II selection strategy](https://pymoo.org/algorithms/moo/nsga2.html)
uses nondomination rank, normalized crowding distance and binary
tournaments. We implement two-objective ranking by sorting (f1,f2)
and finding the first layer whose last f2 strictly exceeds the new f2.
Exact duplicates share a rank. The sorted order within a layer gives
both axes in opposite directions. Sum the normalized neighbor gaps
and protect boundary individuals with infinite distance. Singleton
and two-point layers have protected boundaries. A larger constant
layer gives every candidate zero distance. The split layer retains
the greatest distances, resolving ties by GAUL input order. Tournament
ties keep the first draw. Rank and crowding for mating come from the
union before truncation, or the initial population in generation zero.

This is NSGA-II selection with GAUL's variation operators. All modes
use the same 30-dimensional initialization, clipping, blend and Gaussian
operators. The 190-child modes create 90 pairs and ten mutants. The
100-child mode creates 45 pairs and ten mutants. Thus the last comparison
changes both generation frequency and mutation share. Only the comparison
of fronts with nsga2_190 isolates the parent tournament. Maximin versus
fronts changes both layer fill and truncation.

## Reproduction and checks

Build [the benchmark worker](../benchmarks/README.md) and run from the
source root in a fresh directory.

```sh
worker=build/bench/benchmarks/gaul_benchmark
python3 -B benchmarks/multi/pilot.py "$worker" build/zdt-bounded --bounded --jobs 6
python3 -B benchmarks/multi/bounded_report.py build/zdt-bounded --time-worker "$worker"
```

The [compact results](benchmark/0.1853/zdt-bounded/) include the build
and grid in pilot.json, run records in pilot.csv, both sets at each
checkpoint in checkpoints.csv and separate timings in serial.csv.
Run bounded_report.py with a writable copy of these files and omit
--time-worker to regenerate cells.csv and effects.csv without GAUL.
SHA256SUMS covers the six files distributed here.

The 210 runs use seeds 185200–185209. The 90 completed controls from
6.5 reproduce all 780 checkpoint rows exactly. The 30 previously
resource-limited Pareto runs remain excluded at 100000. All 120 new
trials reached 100000. Short results for new methods are checkpoints
on those trajectories. Initial genome hashes agree across configurations
for every seed. The 190-child modes finish generation 525 at 99850
evaluations. The 100-child mode completes generation 999 at 100000.
Compare archives at identical calls. Survivor metrics describe the
latest completed population, which can lag by part of one generation.

Each cell reports the median of ten trials, omitting undefined Spread.
ZDT3 uses separate segment Spreads. The effects table gives paired
median gains (positive favors the alternative) with 95% percentile
intervals from 10000 paired bootstrap resamples, seed 185301, nearest
rank endpoints. These are exploratory comparisons on pilot seeds.

## Results

Archive IGD at 10000 calls, lower is better. The last column counts
ZDT3 trials covering all five segments at radius 0.01.

| Mode | ZDT1 | ZDT2 | ZDT3 | All five |
| --- | ---: | ---: | ---: | ---: |
| best_set | 0.073247 | 0.471771 | 0.452379 | 0/10 |
| pareto_set | 0.018219 | 0.471771 | 0.200968 | 0/10 |
| maximin | 0.005931 | 0.471771 | 0.181877 | 0/10 |
| fronts | 0.007139 | 0.474221 | 0.033530 | 2/10 |
| nsga2_190 | 0.007170 | 0.007909 | 0.015167 | 10/10 |
| nsga2 | 0.005051 | 0.005173 | 0.011626 | 10/10 |

With 190 children on ZDT2, changing just the parent tournament brings
median unique archive size from 4 to 373. ZDT3 coverage also improves.
The advantage at this early checkpoint does not guarantee the same
ordering later.

At 100000 calls each cell below gives archive IGD / survivor IGD.

| Mode | ZDT1 | ZDT2 | ZDT3 |
| --- | ---: | ---: | ---: |
| best_set | 0.012923 / 0.208456 | 0.046167 / 0.343923 | 0.135908 / 0.469176 |
| maximin | 0.000172 / 0.004404 | 0.000023 / 0.003881 | 0.000217 / 0.004598 |
| fronts | 0.001060 / 0.005992 | 0.000035 / 0.005352 | 0.000448 / 0.005515 |
| nsga2_190 | 0.000176 / 0.005464 | 0.000195 / 0.005248 | 0.000203 / 0.005614 |
| nsga2 | 0.000095 / 0.004907 | 0.000135 / 0.004855 | 0.000132 / 0.005356 |

All four bounded modes cover all five ZDT3 segments in both sets in
every long trial. Maximin retains 100 unique nondominated survivors
in all 30 cases. Its survivor IGD beats nsga2 in 30/30 pairs. Median
survivor Spread is 0.307 versus 0.408 on ZDT1 and 0.306 versus 0.381
on ZDT2. For the archive, nsga2 wins all ten IGD pairs on each of
ZDT1 and ZDT3. Maximin wins all ten on ZDT2. Median archive HV shows
the same ordering but small absolute differences (nsga2 versus maximin
gives 0.876507 versus 0.876381, 0.543129 versus 0.543296 and 1.33159
versus 1.33136). See cells.csv for GD, duplication and segment results.

## Resource costs and decision

Serial reruns used the original GCC 15.2 Release worker under WSL,
one process at a time, rotating the order of the five modes by seed.
Each of the 150 measurements includes startup and writing events to a
temporary file. Python analysis is excluded. More completed generations
also mean more survivor output. These timings describe the whole worker
on this host and cannot isolate selection cost.

| Mode | Median seconds ZDT1 | ZDT2 | ZDT3 | Median peak MiB across tasks | Peak live |
| --- | ---: | ---: | ---: | ---: | ---: |
| best_set | 0.3485 | 0.3479 | 0.3495 | 2.98 | 290 |
| maximin | 0.4539 | 0.4351 | 0.4332 | 3.01 | 290 |
| fronts | 0.3450 | 0.3460 | 0.3462 | 2.99 | 290 |
| nsga2_190 | 0.3472 | 0.3447 | 0.3502 | 3.00 | 290 |
| nsga2 | 0.4175 | 0.4182 | 0.4359 | 2.97 | 200 |

Keep nsga2 as the short-budget reference and maximin as a candidate
for returning a diverse final population at the long budget. For
example, on ZDT3 the paired median archive IGD gain of nsga2 over
maximin is 0.000079 (95% interval 0.000049 to 0.000106), while
survivor IGD favors maximin by 0.000761 (0.000582 to 0.001104).
Check these preferences on independent seeds before changing defaults.
A useful next experiment would combine rank and crowding tournaments
with maximin truncation, fixing the mutation fraction across batch sizes.
